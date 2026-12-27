//! Fixture-specific validation of the unchanged attach-rollback.cpp workload.
//! Only numeric status/counts leave this process. This is not a general
//! marker-path decoder: GetFileAttributesW is L1, with no string capture.
#![cfg_attr(not(test), warn(dead_code_pub_in_binary))]
use shirusu_hook::api::{api_by_import, ApiDef};
use shirusu_trace::{CapturedValue, EventCapture, ReadTrace, TraceEvent, TypedValue, ValueCapture};
use std::collections::{BTreeMap, BTreeSet};
use std::io::Read;

const LIMIT: u64 = 16 * 1024 * 1024;
const REQUIRED: usize = 100;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
enum Failure {
    Input = 1,
    Trace = 2,
    Schema = 3,
    EndMarker = 4,
    StartMarker = 5,
    Writer = 6,
    Pair = 7,
}

#[derive(Debug, PartialEq, Eq)]
struct Counts {
    session: u64,
    process: u64,
    writer: u64,
    start: u64,
    end: u64,
    enters: usize,
    leaves: usize,
    paired: usize,
}

fn fields(
    trace: &ReadTrace,
    e: &TraceEvent,
    api: &ApiDef,
    enter: bool,
) -> Result<Vec<CapturedValue>, Failure> {
    let expected = if enter { api.enter_schema() } else { api.leave_schema() };
    if e.api_id != api.api_id || e.schema_id != expected.schema_id
        || trace.registry.get(e.schema_id) != Some(&expected)
        || e.capture != EventCapture::Captured
    {
        return Err(Failure::Schema);
    }
    let types = trace.registry.types_ref(e.schema_id).ok_or(Failure::Schema)?;
    shirusu_trace::compact::decode_values(types, e.args.as_deref().ok_or(Failure::Schema)?)
        .map_err(|_| Failure::Schema)
}

fn done_name(trace: &ReadTrace, e: &TraceEvent, api: &ApiDef) -> Result<bool, Failure> {
    match fields(trace, e, api, true)?.first() {
        Some(CapturedValue { capture: ValueCapture::Captured, value: TypedValue::Str16(s) }) =>
            Ok(s.iter().copied().eq("exercise-done".encode_utf16())),
        _ => Err(Failure::Schema),
    }
}

fn paired_leave<'a>(events: &[&'a TraceEvent], enter: &TraceEvent) -> Option<&'a TraceEvent> {
    let mut matching = events.iter().copied().filter(|e| e.call_id == enter.call_id);
    let first = matching.next()?;
    let last = matching.next()?;
    (enter.call_id != 0 && first == enter && last.kind == 2 && last.api_id == first.api_id
        && last.sequence > first.sequence && matching.next().is_none()).then_some(last)
}

fn measure(trace: &ReadTrace, target: u32) -> Result<Counts, Failure> {
    if !trace.finalized_cleanly || !trace.issues.is_empty() || !trace.loss_records.is_empty() {
        return Err(Failure::Trace);
    }
    let lookup = |name| api_by_import("kernel32.dll", name).ok_or(Failure::Schema);
    let done_api = lookup("CreateFileW")?;
    let attr_api = lookup("GetFileAttributesW")?;
    let pid_api = lookup("GetCurrentProcessId")?;
    let mut writers = BTreeMap::<(u64, u64, u64), Vec<&TraceEvent>>::new();
    for batch in &trace.batches {
        if batch.raw_pid != target || batch.session_id != trace.header.session_id {
            continue;
        }
        writers.entry((batch.session_id, batch.process_id, batch.thread_id))
            .or_default().extend(batch.events.iter().filter(|e| e.is_top_level()));
    }
    let mut done = None;
    for (identity, events) in &mut writers {
        events.sort_unstable_by_key(|e| e.sequence);
        if events.windows(2).any(|w| w[0].sequence >= w[1].sequence) {
            return Err(Failure::Writer);
        }
        for e in events.iter().copied().filter(|e| e.api_id == done_api.api_id && e.kind == 1) {
            if done_name(trace, e, done_api)? && done.replace((*identity, e)).is_some() {
                return Err(Failure::EndMarker);
            }
        }
    }
    let (identity, end) = done.ok_or(Failure::EndMarker)?;
    let events = writers.get(&identity).ok_or(Failure::Writer)?;
    let leave = paired_leave(events, end).ok_or(Failure::EndMarker)?;
    match fields(trace, leave, done_api, false)?.first() {
        Some(CapturedValue { capture: ValueCapture::Captured, value: TypedValue::U64(n) })
            if *n != u64::MAX && *n != u64::from(u32::MAX) => (),
        _ => return Err(Failure::EndMarker),
    }
    // The final attach begins after rollback-checked, so checked=true.
    // stop is created only after exercise-done. Before that marker, the
    // only successful top-level GetFileAttributesW on this fixture's
    // sole application thread can be the exercise-file check.
    let mut start = None;
    for e in events.iter().copied().filter(|e|
        e.api_id == attr_api.api_id && e.kind == 2 && e.sequence < end.sequence) {
        match fields(trace, e, attr_api, false)?.first() {
            Some(CapturedValue { capture: ValueCapture::Captured, value: TypedValue::U32(n) }) => {
                if *n != u32::MAX {
                    let enter = events.iter().copied().find(|p| p.call_id == e.call_id && p.kind == 1)
                        .ok_or(Failure::StartMarker)?;
                    if paired_leave(events, enter) != Some(e) || enter.api_id != attr_api.api_id {
                        return Err(Failure::StartMarker);
                    }
                    let _ = fields(trace, enter, attr_api, true)?;
                    if start.replace(e.sequence).is_some() {
                        return Err(Failure::StartMarker);
                    }
                }
            }
            _ => return Err(Failure::Schema),
        }
    }
    let start = start.ok_or(Failure::StartMarker)?;
    for expected in [pid_api.enter_schema(), pid_api.leave_schema()] {
        if trace.registry.get(expected.schema_id) != Some(&expected) { return Err(Failure::Schema); }
    }
    let mut pending = BTreeSet::new();
    let mut completed = BTreeSet::new();
    let (mut enters, mut leaves) = (0, 0);
    for e in events.iter().copied().filter(|e| e.sequence > start && e.sequence < end.sequence
        && e.api_id == pid_api.api_id) {
        if e.call_id == 0 || e.capture != EventCapture::Captured { return Err(Failure::Pair); }
        match e.kind {
            1 => {
                if e.schema_id != pid_api.enter_schema_id() || !pending.insert(e.call_id)
                    || completed.contains(&e.call_id) { return Err(Failure::Pair); }
                enters += 1;
            }
            2 => {
                if e.schema_id != pid_api.leave_schema_id() || !pending.remove(&e.call_id)
                    || !completed.insert(e.call_id) { return Err(Failure::Pair); }
                leaves += 1;
            }
            7 | 8 => return Err(Failure::Pair),
            0 | 3..=6 | 9..=u16::MAX => return Err(Failure::Pair),
        }
    }
    if !pending.is_empty() { return Err(Failure::Pair); }
    Ok(Counts { session: identity.0, process: identity.1, writer: identity.2,
        start, end: end.sequence, enters, leaves, paired: completed.len() })
}

impl Counts {
    fn exact(&self) -> bool {
        self.paired == REQUIRED && self.enters == REQUIRED && self.leaves == REQUIRED
    }
}

fn run() -> Result<Counts, Failure> {
    let mut args = std::env::args_os().skip(1);
    let path = args.next().ok_or(Failure::Input)?;
    let target = args.next().and_then(|x| x.to_str()?.parse::<u32>().ok()).ok_or(Failure::Input)?;
    if args.next().is_some() { return Err(Failure::Input); }
    let mut bytes = Vec::new();
    std::fs::File::open(path).map_err(|_| Failure::Input)?
        .take(LIMIT + 1).read_to_end(&mut bytes).map_err(|_| Failure::Input)?;
    if bytes.len() as u64 > LIMIT { return Err(Failure::Input); }
    let trace = shirusu_trace::read_trace(&bytes).map_err(|_| Failure::Trace)?;
    measure(&trace, target)
}

fn main() {
    let status = match run() {
        Ok(c) => {
            let status = if c.exact() { 0 } else { 8 };
            println!("{{\"status\":{status},\"session_id\":{},\"process_id\":{},\"writer\":{},\"start\":{},\"end\":{},\"enter\":{},\"leave\":{},\"paired\":{}}}",
                c.session,c.process,c.writer,c.start,c.end,c.enters,c.leaves,c.paired);
            status
        }
        Err(f) => {
            let status = f as u8;
            println!("{{\"status\":{status}}}");
            status
        }
    };
    if status != 0 { std::process::exit(1); }
}

#[cfg(test)]
mod tests {
    use super::*;
    use shirusu_trace::{EventBatch, PayloadRef, TraceWriter, proto::{CaptureEnvironment, SessionMetadata}};
    #[derive(Clone, Copy)]
    enum Case { Exact, Deficit, Extra, Ambiguous, MissingStart, UnpairedStart, MissingEnd, UnpairedEnd, WrongWriter, DuplicatePid, UnpairedPid }
    fn captured(value: TypedValue) -> CapturedValue { CapturedValue{capture: ValueCapture::Captured,value} }
    fn event(api: &ApiDef, kind: u16, id: u64, seq: u64, values: Vec<CapturedValue>) -> TraceEvent {
        let (schema_id, types) = if kind==1 {(api.enter_schema_id(), api.enter_fields)} else {(api.leave_schema_id(),api.leave_fields)};
        let tys = types.iter().map(|f|f.1).collect::<Vec<_>>();
        let args = shirusu_trace::compact::encode_values(&tys, &values).unwrap();
        TraceEvent { kind, sequence:seq, timestamp_qpc:seq, call_id:id, parent_call_id:0, api_id:api.api_id,
            schema_id, capture:EventCapture::Captured,payload:PayloadRef::None,args:Some(args),global_order:None }
    }
    fn test_trace(case: Case) -> ReadTrace {
        let pid = api_by_import("kernel32.dll","GetCurrentProcessId").unwrap();
        let attr = api_by_import("kernel32.dll","GetFileAttributesW").unwrap();
        let done = api_by_import("kernel32.dll","CreateFileW").unwrap();
        let env = CaptureEnvironment{session:SessionMetadata{session_id:71, qpc_frequency:1000, ..Default::default()},..Default::default()};
        let mut w = TraceWriter::new(Vec::new(),env).unwrap();
        for api in [pid,attr,done] { w.register_schema(api.enter_schema()).unwrap();w.register_schema(api.leave_schema()).unwrap(); }
        let mut events=Vec::new();
        let mut seq=1;
        let mut append = |events:&mut Vec<TraceEvent>, api:&ApiDef,kind,id,values| {
            events.push(event(api,kind,id,seq,values));seq+=1;
        };
        // Background PID before start and after end must not compensate for missing exercise pairs.
        for id in [1,2,3] {
            append(&mut events,pid,1,id,vec![]);
            append(&mut events,pid,2,id,vec![captured(TypedValue::U32(9)),captured(TypedValue::U32(0))]);
        }
        append(&mut events,attr,1,10,vec![captured(TypedValue::U64(24))]);
        append(&mut events,attr,2,10,vec![captured(TypedValue::U32(u32::MAX)),captured(TypedValue::U32(2))]);
        let mut other=Vec::new();
        if !matches!(case,Case::MissingStart) {
            let dest=if matches!(case,Case::WrongWriter){&mut other}else{&mut events};
            if !matches!(case,Case::UnpairedStart) {append(dest,attr,1,11,vec![captured(TypedValue::U64(25))]);}
            append(dest,attr,2,11,vec![captured(TypedValue::U32(32)),captured(TypedValue::U32(0))]);
        }
        if matches!(case,Case::Ambiguous) {
            append(&mut events,attr,1,12,vec![captured(TypedValue::U64(26))]);
            append(&mut events,attr,2,12,vec![captured(TypedValue::U32(32)),captured(TypedValue::U32(0))]);
        }
        let count=match case{Case::Deficit=>99,Case::Extra=>101,Case::Exact|Case::Ambiguous|Case::MissingStart|Case::UnpairedStart|Case::MissingEnd|Case::UnpairedEnd|Case::WrongWriter|Case::DuplicatePid|Case::UnpairedPid=>100};
        for i in 0..count {
            let id=100+i;
            append(&mut events,pid,1,id,vec![]);
            if matches!(case,Case::DuplicatePid) && i==2 {append(&mut events,pid,1,id,vec![]);}
            if !(matches!(case,Case::UnpairedPid) && i==2) {
                append(&mut events,pid,2,id,vec![captured(TypedValue::U32(9)),captured(TypedValue::U32(0))]);
            }
        }
        if !matches!(case,Case::MissingEnd) {
            append(&mut events,done,1,500,vec![captured(TypedValue::Str16("exercise-done".encode_utf16().collect())),
                captured(TypedValue::U32(0)),captured(TypedValue::U32(0)),captured(TypedValue::U64(0)),
                captured(TypedValue::U32(0)),captured(TypedValue::U32(0)),captured(TypedValue::U64(0))]);
            if !matches!(case,Case::UnpairedEnd) {append(&mut events,done,2,500,vec![captured(TypedValue::U64(42)),captured(TypedValue::U32(0))]);}
        }
        append(&mut events,pid,1,600,vec![]);
        append(&mut events,pid,2,600,vec![captured(TypedValue::U32(9)),captured(TypedValue::U32(0))]);
        for (n,e) in events.iter_mut().enumerate() {e.sequence=n as u64+1;}
        for (n,e) in other.iter_mut().enumerate() {e.sequence=n as u64+1;}
        w.write_batch(&EventBatch{session_id:71,process_id:1,raw_pid:9,thread_id:1,qpc_frequency:1000,events}).unwrap();
        if !other.is_empty(){w.write_batch(&EventBatch{session_id:71,process_id:1,raw_pid:9,thread_id:2,qpc_frequency:1000,events:other}).unwrap();}
        shirusu_trace::read_trace(&w.finish(Default::default()).unwrap()).unwrap()
    }
    #[test]
    fn marker_scoping_excludes_extra_background_pairs() {
        for (c,n) in [(Case::Exact,100),(Case::Deficit,99),(Case::Extra,101)] {
            let result=measure(&test_trace(c),9).unwrap();
            assert_eq!((result.enters,result.leaves,result.paired),(n,n,n));
            assert_eq!(result.exact(), n == REQUIRED);
        }
    }
    #[test]
    fn marker_scoping_rejects_ambiguous_missing_unpaired_and_wrong_writer() {
        for (c,f) in [(Case::Ambiguous,Failure::StartMarker),(Case::MissingStart,Failure::StartMarker),
            (Case::UnpairedStart,Failure::StartMarker),(Case::WrongWriter,Failure::StartMarker),
            (Case::MissingEnd,Failure::EndMarker),(Case::UnpairedEnd,Failure::EndMarker),
            (Case::DuplicatePid,Failure::Pair),(Case::UnpairedPid,Failure::Pair)] {
            assert_eq!(measure(&test_trace(c),9),Err(f));
        }
    }
}
