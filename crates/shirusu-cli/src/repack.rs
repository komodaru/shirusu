//! Offline lossless container recompression, not recovery or new capture.

use super::{parse_args, prepare_output, ToolError};
use shirusu_trace::container::{
    compress_chunk, decode_payload, parse_header, parse_raw_header, serialize_header, BlockType,
    Compression, HEADER_LEN, MAX_RAW_LEN, MAX_STORED_LEN,
};
use shirusu_trace::proto::{BlockIndex, IndexEntry};
use shirusu_trace::stream::{StreamItem, TraceStream};
use shirusu_trace::writer::MAX_INDEX_ENTRIES;
use shirusu_trace::{Result, TraceError};
use std::fs::File;
use std::io::{BufReader, BufWriter, ErrorKind, Read, Seek, Write};

#[derive(Default)]
struct RepackStats {
    input_bytes: u64,
    output_bytes: u64,
    compressed_blocks: usize,
}

fn invalid(reason: impl Into<String>) -> TraceError {
    TraceError::InvalidInput(reason.into())
}

// Use the production bounded Reader to reject dirty input and verify output before publishing.
// A cleanly written trace can still legitimately declare event loss; keep those records as-is.
fn validate(file: &mut File) -> Result<()> {
    file.rewind()?;
    let mut stream = TraceStream::open(BufReader::new(file))?;
    let mut finalization = None;
    let mut has_index = false;
    let mut loss_count = 0;
    while let Some(item) = stream.next_item()? {
        match item {
            StreamItem::Index(_) => has_index = true,
            StreamItem::Loss(records) => loss_count += records.len() as u64,
            StreamItem::Finalization {
                finalization: fin,
                cleanly,
            } => {
                if !cleanly || finalization.is_some() {
                    return Err(invalid(
                        "expected one clean finalization; use repair for dirty traces",
                    ));
                }
                finalization = Some(fin);
            }
            _ => {}
        }
    }
    let summary = stream.finish()?;
    if let Some(issue) = summary.issues.first() {
        return Err(invalid(format!(
            "trace is not clean: {issue:?}; use repair if needed"
        )));
    }
    let fin = finalization.ok_or_else(|| invalid("trace is not finalized; use repair if needed"))?;
    if fin.total_events != summary.total_events || fin.total_loss_records != loss_count {
        return Err(invalid("trace finalization does not match observed events and loss records"));
    }
    if has_index && !summary.index_matches_scan {
        return Err(invalid("trace index does not match the block scan"));
    }
    Ok(())
}

fn repack(mut input: impl Read, mut output: impl Write) -> Result<RepackStats> {
    let mut stats = RepackStats::default();
    let mut index_entries = Vec::new();
    let mut output_offsets = Vec::new();
    let mut index_limit = false;
    let mut saw_index = false;
    let mut saw_final = false;
    let mut sequence = 0;
    loop {
        let mut bytes = [0u8; HEADER_LEN];
        match input.read(&mut bytes[..1]) {
            Ok(0) => break,
            Ok(_) => {}
            Err(e) if e.kind() == ErrorKind::Interrupted => continue,
            Err(e) => return Err(e.into()),
        }
        input.read_exact(&mut bytes[1..])?;
        let at = stats.input_bytes;
        let corrupt = |why: &str| TraceError::CorruptBlock {
            offset: at,
            reason: why.into(),
        };
        let raw = parse_raw_header(&bytes).ok_or_else(|| corrupt("invalid header"))?;
        if raw.header_len as usize != HEADER_LEN
            || raw.reserved != 0
            || raw.stored_len > MAX_STORED_LEN
            || raw.raw_len > MAX_RAW_LEN
        {
            return Err(corrupt("invalid header fields or oversized block"));
        }
        let mut stored = vec![0; raw.stored_len as usize];
        input.read_exact(&mut stored)?;
        let (mut header, true) = parse_header(&bytes, &stored)
            .ok_or_else(|| corrupt("invalid block encoding"))?
        else {
            return Err(corrupt("CRC mismatch"));
        };
        let kind = header.block_type;
        if header.sequence != sequence
            || (sequence == 0) != (kind == BlockType::Header)
            || saw_final
            || (saw_index && kind != BlockType::Finalization)
        {
            return Err(corrupt("unexpected block order or sequence"));
        }

        let mut changed = None;
        match kind {
            BlockType::Index => {
                saw_index = true;
                if index_limit {
                    return Err(invalid("input has an index exceeding the supported scan limit"));
                }
                let original = decode_payload(&header, &stored)?;
                let mut index = BlockIndex::decode(&original)?;
                // Index is the only decoded message we re-encode. Don't silently erase
                // extension fields or accept offsets from a noncanonical/incorrect Index.
                if index.entries != index_entries || original != index.encode() {
                    return Err(corrupt("unsupported or inconsistent index"));
                }
                for (e, offset) in index.entries.iter_mut().zip(&output_offsets) {
                    e.offset = *offset;
                }
                let raw = index.encode();
                if raw != original {
                    header.raw_len = raw.len() as u32;
                    let encoded = (header.compression == Compression::Zstd)
                        .then(|| compress_chunk(&raw))
                        .filter(|compressed| compressed.len() < raw.len());
                    header.compression = if encoded.is_some() {
                        Compression::Zstd
                    } else {
                        Compression::None
                    };
                    changed = Some(encoded.unwrap_or(raw));
                }
            }
            BlockType::Finalization => saw_final = true,
            BlockType::Environment | BlockType::Schema | BlockType::SchemaCheckpoint
                if header.compression == Compression::None =>
            {
                let compressed = compress_chunk(&stored);
                if compressed.len() < stored.len() {
                    header.compression = Compression::Zstd;
                    changed = Some(compressed);
                    stats.compressed_blocks += 1;
                }
            }
            _ => {} // Event, Blob, Loss and extension Blocks retain exact stored bytes.
        }
        if !saw_index && !saw_final && !index_limit {
            if index_entries.len() == MAX_INDEX_ENTRIES {
                index_limit = true;
                index_entries.clear();
                output_offsets.clear();
            } else {
                index_entries.push(IndexEntry {
                    offset: at,
                    block_type: u32::from(kind.code()),
                    sequence,
                });
                output_offsets.push(stats.output_bytes);
            }
        }

        stats.input_bytes += (HEADER_LEN + stored.len()) as u64;
        if let Some(encoded) = changed {
            header.stored_len = encoded.len() as u32;
            output.write_all(&serialize_header(&header, &encoded))?;
            output.write_all(&encoded)?;
            stats.output_bytes += (HEADER_LEN + encoded.len()) as u64;
        } else {
            output.write_all(&bytes)?;
            output.write_all(&stored)?;
            stats.output_bytes += (HEADER_LEN + stored.len()) as u64;
        }
        sequence += 1;
    }
    if !saw_final {
        return Err(invalid("missing finalization"));
    }
    output.flush()?;
    Ok(stats)
}

pub(crate) fn cmd_repack(args: &[String]) -> std::result::Result<(), ToolError> {
    let parsed = parse_args(args, &["compress-metadata"])?;
    parsed.validate_options(&["compress-metadata", "output"])?;
    let ([input], Some(output), true) = (
        parsed.positional.as_slice(),
        parsed.opt("output"),
        parsed.has("compress-metadata"),
    ) else {
        return Err(ToolError::Usage(
            "repack requires <trace> --compress-metadata --output <new path>".into(),
        ));
    };
    if std::path::Path::new(output).symlink_metadata().is_ok() {
        return Err(ToolError::Runtime(format!(
            "repack output already exists: {output}"
        )));
    }

    let work = || -> Result<RepackStats> {
        let mut source = File::open(input)?;
        validate(&mut source)?;
        source.rewind()?;
        // The final publication must never replace an existing destination, including
        // an alias to the input or a path created while this command was running.
        let mut tmp = prepare_output(input, output).map_err(|err| invalid(match err {
            ToolError::Runtime(message) => message,
            _ => "could not prepare repack output".to_string(),
        }))?;
        let stats = repack(BufReader::new(source), BufWriter::new(tmp.as_file_mut()))?;
        validate(tmp.as_file_mut())?;
        tmp.as_file().sync_all()?;
        tmp.persist_noclobber(output)
            .map_err(|err| TraceError::Io(err.error))?;
        Ok(stats)
    };
    let stats = work().map_err(|err| ToolError::Runtime(format!("repack: {err}")))?;
    println!(
        "repacked: {} -> {} bytes ({} metadata blocks compressed)",
        stats.input_bytes, stats.output_bytes, stats.compressed_blocks
    );
    Ok(())
}
