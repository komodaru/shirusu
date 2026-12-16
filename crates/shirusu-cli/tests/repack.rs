use shirusu_trace::compact::encode_values;
use shirusu_trace::container::{decode_payload, parse_header, BlockHeader, BlockType, Compression};
use shirusu_trace::proto::{integrity_level, loss_kind, CaptureEnvironment, LossRecord, SessionMetadata};
use shirusu_trace::schema::make_schema;
use shirusu_trace::{
    read_trace, CapturedValue, EventBatch, EventCapture, FinalizationInfo, PayloadRef, TraceEvent,
    TraceWriter, Ty, TypedValue, WriterOptions,
};
use std::fs;
use std::path::Path;
use std::process::{Command, Output};

fn fixture(with_index: bool) -> Vec<u8> {
    let mut env = CaptureEnvironment {
        session: SessionMetadata {
            session_id: 42,
            created_by: "test".into(),
            qpc_frequency: 10_000_000,
        },
        capture_config: "unchanged metadata ".repeat(600),
        ..Default::default()
    };
    let mut w = TraceWriter::with_options(
        Vec::new(),
        env.clone(),
        WriterOptions {
            max_index_entries: if with_index { 0 } else { 1 },
            ..Default::default()
        },
    )
    .unwrap();

    let mut schema = make_schema(1, "demo!test/enter", vec![("x".into(), Ty::U32, 0)]);
    schema.annotation = "independently useful annotation ".repeat(400);
    w.register_schema(schema).unwrap();
    let blob = w.add_payload(&[46u8; 240]).unwrap();
    w.write_batch(&EventBatch {
        session_id: 42,
        process_id: 1,
        raw_pid: 1,
        thread_id: 1,
        qpc_frequency: 10_000_000,
        events: vec![TraceEvent {
            kind: 1,
            sequence: 1,
            timestamp_qpc: 1_000,
            call_id: 1,
            parent_call_id: 0,
            api_id: 1,
            schema_id: 1,
            capture: EventCapture::Captured,
            payload: PayloadRef::Blob(blob),
            args: Some(encode_values(&[Ty::U32], &[CapturedValue::captured(TypedValue::U32(99))]).unwrap()),
            global_order: Some(1),
        }],
    })
    .unwrap();
    w.write_loss_records(&[LossRecord {
        kind: loss_kind::COUNTERS,
        count: 3,
        ..Default::default()
    }])
    .unwrap();
    env.capture_config.push_str("; late environment update");
    w.update_environment(&env).unwrap();
    w.finish(FinalizationInfo {
        capture_coverage: integrity_level::DEGRADED,
        event_integrity: integrity_level::LOST,
        semantic_completeness: integrity_level::COMPLETE,
        notes: vec!["unchanged integrity declaration, not a repair".into()],
    })
    .unwrap()
}

fn blocks(mut data: &[u8]) -> Vec<(BlockHeader, &[u8])> {
    let mut list = Vec::new();
    while !data.is_empty() {
        let size = u32::from_le_bytes(data[16..20].try_into().unwrap()) as usize;
        let payload = &data[32..32 + size];
        let (header, crc_matches) = parse_header(&data[..32], payload).unwrap();
        assert!(crc_matches);
        list.push((header, payload));
        data = &data[32 + size..];
    }
    list
}

fn run(dir: &Path, input: &str, output: &str) -> Output {
    Command::new(env!("CARGO_BIN_EXE_shirusu"))
        .current_dir(dir)
        .args(["repack", input, "--compress-metadata", "--output", output])
        .output()
        .unwrap()
}

#[test]
fn repack_preserves_all_data_and_index_and_is_idempotent() {
    let dir = tempfile::tempdir().unwrap();
    let before = fixture(true);
    let input = dir.path().join("old.trace");
    fs::write(&input, &before).unwrap();

    let command = run(dir.path(), "old.trace", "compressed.trace");
    assert!(command.status.success(), "{:?}", command);
    let after = fs::read(dir.path().join("compressed.trace")).unwrap();
    assert_eq!(fs::read(input).unwrap(), before);
    assert!(after.len() < before.len() / 3);
    let old = blocks(&before);
    let new = blocks(&after);
    assert_eq!(old.len(), new.len());
    let mut compressed = 0;
    for ((old_head, old_payload), (new_head, new_payload)) in old.iter().zip(&new) {
        assert_eq!(old_head.block_type, new_head.block_type);
        assert_eq!(old_head.sequence, new_head.sequence);
        match old_head.block_type {
            BlockType::Environment | BlockType::Schema | BlockType::SchemaCheckpoint => {
                assert_eq!(old_head.compression, Compression::None);
                assert_eq!(new_head.compression, Compression::Zstd);
                assert_eq!(
                    decode_payload(old_head, old_payload).unwrap(),
                    decode_payload(new_head, new_payload).unwrap(),
                );
                compressed += 1;
            }
            BlockType::Index => assert_ne!(old_payload, new_payload),
            _ => assert_eq!(old_payload, new_payload),
        }
    }
    assert_eq!(compressed, 4);
    let original = read_trace(&before).unwrap();
    let compact = read_trace(&after).unwrap();
    assert!(compact.index_matches_scan && compact.finalized_cleanly && compact.issues.is_empty());
    assert_eq!(original.environment, compact.environment);
    assert_eq!(original.schemas, compact.schemas);
    assert_eq!(original.batches, compact.batches);
    assert_eq!(original.blobs, compact.blobs);
    assert_eq!(original.loss_records, compact.loss_records);
    assert_eq!(original.finalization, compact.finalization);

    let result = run(dir.path(), "compressed.trace", "twice.trace");
    assert!(result.status.success(), "{:?}", result);
    assert_eq!(after, fs::read(dir.path().join("twice.trace")).unwrap());
}

#[test]
fn compressed_schema_and_checkpoint_recover_independently() {
    let dir = tempfile::tempdir().unwrap();
    fs::write(dir.path().join("old.trace"), fixture(true)).unwrap();
    let output = run(dir.path(), "old.trace", "new.trace");
    assert!(output.status.success(), "{:?}", output);
    let good = fs::read(dir.path().join("new.trace")).unwrap();
    for kind in [BlockType::Schema, BlockType::SchemaCheckpoint] {
        let mut broken = good.clone();
        let mut pos = 0;
        for (header, payload) in blocks(&good) {
            if header.block_type == kind {
                broken[pos + 32] ^= 1;
                break;
            }
            pos += 32 + payload.len();
        }
        let recovered = read_trace(&broken).unwrap();
        let expected = read_trace(&good).unwrap();
        assert!(!recovered.issues.is_empty());
        assert_eq!(recovered.batches, expected.batches);
        assert_eq!(recovered.schemas, expected.schemas);
        assert_eq!(recovered.blobs, expected.blobs);
    }
}

#[test]
fn repack_preserves_deliberately_unindexed_trace() {
    let dir = tempfile::tempdir().unwrap();
    let source = fixture(false);
    fs::write(dir.path().join("old.trace"), &source).unwrap();
    let output = run(dir.path(), "old.trace", "new.trace");
    assert!(output.status.success(), "{:?}", output);
    let after = fs::read(dir.path().join("new.trace")).unwrap();
    let old = read_trace(&source).unwrap();
    let new = read_trace(&after).unwrap();
    assert!(old.stored_index.is_none() && new.stored_index.is_none());
    assert_eq!(old.finalization, new.finalization);
    assert!(new.issues.is_empty() && new.finalized_cleanly);
}

#[test]
fn repack_refuses_dirty_input_and_never_clobbers() {
    let dir = tempfile::tempdir().unwrap();
    let clean = fixture(true);
    let mut dirty = clean.clone();
    dirty.truncate(clean.len() - 1);
    let mut corrupt = clean.clone();
    corrupt[56 + 32] ^= 1;
    let decoded_blocks = blocks(&clean);
    let (head, payload) = decoded_blocks.last().unwrap();
    assert_eq!(head.block_type, BlockType::Finalization);
    let unfinalized = &clean[..clean.len() - payload.len() - 32];
    for bytes in [dirty.as_slice(), corrupt.as_slice(), unfinalized] {
        fs::write(dir.path().join("input.trace"), bytes).unwrap();
        assert_eq!(run(dir.path(), "input.trace", "output.trace").status.code(), Some(1));
        assert!(!dir.path().join("output.trace").exists());
        assert_eq!(fs::read_dir(dir.path()).unwrap().count(), 1);
    }
    fs::write(dir.path().join("input.trace"), &clean).unwrap();
    fs::write(dir.path().join("output.trace"), b"existing").unwrap();
    assert_eq!(run(dir.path(), "input.trace", "output.trace").status.code(), Some(1));
    assert_eq!(fs::read(dir.path().join("output.trace")).unwrap(), b"existing");
    assert_eq!(run(dir.path(), "input.trace", "input.trace").status.code(), Some(1));
    assert_eq!(fs::read(dir.path().join("input.trace")).unwrap(), clean);
    fs::hard_link(dir.path().join("input.trace"), dir.path().join("alias.trace")).unwrap();
    assert_eq!(run(dir.path(), "input.trace", "alias.trace").status.code(), Some(1));
    assert_eq!(fs::read(dir.path().join("alias.trace")).unwrap(), clean);
}

#[test]
fn unsupported_index_extension_rolls_back_partially_written_output() {
    use shirusu_trace::container::serialize_header;

    let dir = tempfile::tempdir().unwrap();
    let mut extended = Vec::new();
    for (mut head, payload) in blocks(&fixture(true)) {
        let mut raw_index;
        let keep = if head.block_type == BlockType::Index {
            raw_index = decode_payload(&head, payload).unwrap();
            // Valid Protobuf unknown varint field 2, which Reader ignores.
            raw_index.extend([0x10, 0x01]);
            head.stored_len = raw_index.len() as u32;
            head.raw_len = head.stored_len;
            raw_index.as_slice()
        } else {
            payload
        };
        extended.extend(serialize_header(&head, keep));
        extended.extend_from_slice(keep);
    }
    let old = read_trace(&extended).unwrap();
    assert!(old.finalized_cleanly && old.index_matches_scan && old.issues.is_empty());
    let input = dir.path().join("input.trace");
    fs::write(&input, &extended).unwrap();
    let result = run(dir.path(), "input.trace", "output.trace");
    assert_eq!(result.status.code(), Some(1));
    assert!(
        String::from_utf8_lossy(&result.stderr).contains("unsupported or inconsistent index"),
        "{result:?}",
    );
    assert!(!dir.path().join("output.trace").exists());
    assert_eq!(fs::read_dir(dir.path()).unwrap().count(), 1);
    assert_eq!(fs::read(input).unwrap(), extended);
}
