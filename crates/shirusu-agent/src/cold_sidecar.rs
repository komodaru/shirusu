//! Versioned, opt-in numeric diagnostic sidecar. Not a Ring or trace ABI.
//! Little-endian u64 header: magic, version, session, raw PID, capacity,
//! reserved rows, contention/overflow flag, reserved zero. Row: commit index
//! (1-based, zero means uncommitted), raw TID, miss ordinal, ColdReason code,
//! 0 for registration or EventKind+1 for event, API ID, call ID. No arguments
//! or pointers. Read only after target exit; partial means evidence is missing,
//! never that capture succeeded. A reader must validate exact length/header.
use super::ColdAttempt;
use std::sync::atomic::{AtomicU64, AtomicUsize, Ordering};

pub const MAGIC: u64 = 0x3144_4c4f_4352_4853;
pub const VERSION: u64 = 1;
pub const CAPACITY: usize = 4096;
pub const HEADER_WORDS: usize = 8;
pub const ROW_WORDS: usize = 7;
pub const WORDS: usize = HEADER_WORDS + CAPACITY * ROW_WORDS;
pub type MappingWords = [AtomicU64; WORDS];

/// Diagnostic views are deliberately process-lifetime: no unmapping in a
/// Detour or a late Agent reference. Multiple attaches are allowed, but the
/// lifetime allocation is capped (about 3.5 MiB at the current capacity).
pub const MAX_MAPPINGS_PER_PROCESS: usize = 16;

/// Called only during optional initialization, before hooks. Never wrap or
/// reuse a reservation, including on a subsequent file/mapping error.
pub fn reserve_mapping(reservations: &AtomicUsize) -> Option<usize> {
    reservations.try_update(Ordering::Relaxed, Ordering::Relaxed,
        |n| (n < MAX_MAPPINGS_PER_PROCESS).then(|| n + 1)).ok()
}

pub fn initialize(words: &[AtomicU64; WORDS], session: u64, pid: u32) {
    // Mapping is freshly created and exclusive until the sink is published.
    for word in words {
        word.store(0, Ordering::Relaxed);
    }
    words[1].store(VERSION, Ordering::Relaxed);
    words[2].store(session, Ordering::Relaxed);
    words[3].store(u64::from(pid), Ordering::Relaxed);
    words[4].store(CAPACITY as u64, Ordering::Relaxed);
    words[0].store(MAGIC, Ordering::Release);
}

pub fn push(words: &[AtomicU64; WORDS], row: ColdAttempt) {
    // One unique reservation per attempt; if an OS thread is terminated after
    // reserving, its uncommitted row never becomes another thread's row.
    // Bounded CAS attempts: diagnostics themselves must not spin forever
    // under Loader Lock. On contention or exhaustion mark explicit partial
    // evidence and return. The reservation never wraps or exceeds capacity.
    let mut index = words[5].load(Ordering::Relaxed);
    let mut claimed = false;
    for _ in 0..8 {
        if index >= CAPACITY as u64 { break; }
        match words[5].compare_exchange(index, index + 1, Ordering::Relaxed, Ordering::Relaxed) {
            Ok(_) => { claimed = true; break; }
            Err(current) => index = current,
        }
    }
    if !claimed {
        words[6].store(1, Ordering::Release);
        return;
    }
    let offset = HEADER_WORDS + index as usize * ROW_WORDS;
    let values = [row.thread_id, row.ordinal, row.reason as u64,
        row.event.map_or(0, |kind| kind as u64 + 1), u64::from(row.api_id), row.call_id];
    for (word, value) in words[offset + 1..offset + ROW_WORDS].iter().zip(values) {
        word.store(value, Ordering::Relaxed);
    }
    words[offset].store(index + 1, Ordering::Release);
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::ColdReason;
    use shirusu_transport::descriptor::EventKind;

    #[test]
    fn lifetime_mapping_reservation_is_bounded_even_across_concurrent_attaches() {
        let reservations = AtomicUsize::new(0);
        let successes = AtomicUsize::new(0);
        let observed = AtomicUsize::new(0);
        std::thread::scope(|scope| {
            for _ in 0..8 {
                let reservations = &reservations;
                let successes = &successes;
                let observed = &observed;
                scope.spawn(move || {
                    for _ in 0..16 {
                        if let Some(ordinal) = reserve_mapping(reservations) {
                            successes.fetch_add(1, Ordering::Relaxed);
                            let bit = 1usize << ordinal;
                            assert_eq!(observed.fetch_or(bit, Ordering::Relaxed) & bit, 0);
                        }
                    }
                });
            }
        });
        assert_eq!(successes.load(Ordering::Relaxed), MAX_MAPPINGS_PER_PROCESS);
        assert_eq!(reservations.load(Ordering::Relaxed), MAX_MAPPINGS_PER_PROCESS);
        assert_eq!(observed.load(Ordering::Relaxed), (1usize << MAX_MAPPINGS_PER_PROCESS) - 1);
        assert_eq!(reserve_mapping(&reservations), None);
        let invalid = AtomicUsize::new(usize::MAX);
        assert_eq!(reserve_mapping(&invalid), None);
        assert_eq!(invalid.load(Ordering::Relaxed), usize::MAX);
    }

    #[test]
    fn exact_committed_numeric_rows_and_bounded_overflow() {
        let words = std::array::from_fn(|_| AtomicU64::new(0));
        initialize(&words, 7, 9);
        assert_eq!(words[0].load(Ordering::Acquire), MAGIC);
        assert_eq!(words[1].load(Ordering::Relaxed), VERSION);
        // Simulate termination after reserving row zero, never commit it.
        words[5].store(1, Ordering::Relaxed);
        std::thread::scope(|scope| {
            for tid in 1..=4 {
                let words = &words;
                scope.spawn(move || {
                    for ordinal in 1..=1024 {
                        push(words, ColdAttempt { thread_id: tid, ordinal, reason: ColdReason::LoaderDenied,
                            event: Some(EventKind::CallEnter), api_id: 38, call_id: ordinal });
                    }
                });
            }
        });
        // Under extreme contention a diagnostic may be declined; the flag
        // makes that explicit. Fill any remaining slots with unique rows,
        // then force an additional over-capacity attempt.
        for ordinal in 1..=CAPACITY as u64 {
            push(&words, ColdAttempt { thread_id: 5, ordinal, reason: ColdReason::LoaderDenied,
                event: Some(EventKind::CallEnter), api_id: 38, call_id: ordinal });
        }
        assert_eq!(words[5].load(Ordering::Acquire), CAPACITY as u64);
        assert_eq!(words[6].load(Ordering::Acquire), 1);
        assert_eq!(words[HEADER_WORDS].load(Ordering::Acquire), 0);
        let mut seen = std::collections::BTreeSet::new();
        for index in 1..CAPACITY {
            let offset = HEADER_WORDS + index * ROW_WORDS;
            assert_eq!(words[offset].load(Ordering::Acquire), index as u64 + 1);
            let values: Vec<_> = words[offset + 1..offset + ROW_WORDS].iter().map(|x| x.load(Ordering::Relaxed)).collect();
            assert!((1..=5).contains(&values[0]));
            assert!((1..=CAPACITY as u64).contains(&values[1]));
            assert_eq!(&values[2..], &[ColdReason::LoaderDenied as u64, 2, 38, values[1]]);
            assert!(seen.insert((values[0], values[1])));
        }
        assert_eq!(seen.len(), CAPACITY - 1);
    }
}
