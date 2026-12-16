"""Checksummed Sokoban x86 pilot; raw capture stays in the runner temp directory."""
import argparse
import base64
from collections import Counter, defaultdict
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import tempfile

GAME_COMMIT = "03b8891db62cc95e217c3a982df1f8a5d694f563"
FIXTURES = {
    "sokoban.exe": (5632, "786243df4265aec8040976b357828977af66a8975a5bb0ab85d8fdae25e1653b"),
    "level.txt": (896, "8300ab6d0f667d3e4567a01b3f0524d238f32ca3228fced6019c137756643a98"),
    "moves.txt": (86, "47193a91701dba6c4062c65f4d708805fb9263b1f6e74a54b73adeb6932a26f8"),
}
APIS = ("CreateFileA", "CreateFileW", "ReadFile", "WriteFile", "CloseHandle")
KEYS = {"kernel32!" + name: name for name in APIS}
SAKE_RENDER = "95b868bfd9d3ee4f6cf43c8d6bd4112b9904e6ed53ea15003f04f45ac01e1fd5"

def digest(data):
    return hashlib.sha256(data).hexdigest()

def load_fixtures(root):
    exe = base64.b64decode(b"".join((root / "sokoban.exe.b64").read_bytes().split()), validate=True)
    data = {"sokoban.exe": exe, **{f: (root / f).read_bytes() for f in ("moves.txt", "level.txt")}}
    for name, payload in data.items():
        if (len(payload), digest(payload)) != FIXTURES[name]:
            raise ValueError("fixture_integrity_failed")
    if not exe.startswith(b"MZ") or len(exe) < 64:
        raise ValueError("fixture_pe_invalid")
    pe = int.from_bytes(exe[60:64], "little")
    if exe[pe:pe+6] != b"PE\x00\x00\x4c\x01":
        raise ValueError("fixture_pe_not_i686")
    return data

def number(value):
    if type(value) is int:
        return value
    if isinstance(value, str) and re.fullmatch(r"0x[0-9a-fA-F]{1,16}", value):
        return int(value, 16)
    return None

def field(event, name):
    entry = event["fields"].get(name, {})
    return entry.get("value") if entry.get("capture") == "captured" else None

def output_bytes(event, name, size):
    if size == 0:
        return b""
    value = field(event, name)
    if isinstance(value, str) and len(value) == size * 2 and re.fullmatch(r"[a-f0-9]+", value):
        return bytes.fromhex(value)
    return None

def handle(event, name):
    h = number(field(event, name))
    return h if h not in {None, 0, 0xFFFFFFFF, 0xFFFFFFFFFFFFFFFF} else None

def map_stats(path, data, opened, closed, reads, missing):
    whole = not missing and (len(data), digest(data)) == FIXTURES["level.txt"]
    return {
        "identification": "path" if path else ("unique_file_content" if whole and opened else "unobserved"),
        "open_observed": opened,
        "close_observed": closed,
        "read_calls": reads,
        "read_bytes_captured": len(data),
        "read_payloads_incomplete": missing,
        "observed_bytes_sha256": digest(data) if data else None,
        "exact_fixture_bytes": whole,
    }

def observed(trace_rows, inspect, baseline):
    order = [number(e.get("global_order")) for e in trace_rows if e.get("api") in KEYS]
    globally_ordered = bool(order) and None not in order and len(order) == len(set(order))
    order = (lambda e: e["global_order"]) if globally_ordered else (lambda e: e["index"])
    rows = sorted((e for e in trace_rows if e.get("api") in KEYS), key=order)
    counts = {api: Counter() for api in APIS}
    pending, opens, candidates = {}, {}, []
    unbound_reads, unpaired = 0, 0
    write_groups, write_issues = defaultdict(bytearray), Counter()
    written = Counter()
    for e in rows:
        api = KEYS[e["api"]]
        phase = e["phase"]
        key = (e["process_id"], e["call_id"], api)
        if phase not in {"enter", "leave", "completed", "aborted"}:
            continue
        counts[api][phase] += 1
        if phase == "enter":
            unpaired += key in pending
            pending[key] = e
            continue
        before = pending.pop(key, None)
        if before is None or phase != "leave":
            unpaired += 1
            continue
        pid = e["process_id"]
        successful = number(field(e, "return")) not in {None, 0}
        if api in ("CreateFileA", "CreateFileW"):
            h = handle(e, "return")
            path = field(before, "lpFileName")
            named = isinstance(path, str) and not path.startswith("0x") and re.split(r"[\\/]", path)[-1].lower() == "level.txt"
            if h is not None:
                if (pid, h) in opens:
                    candidates.append(opens.pop((pid, h)))
                opens[(pid, h)] = [named, bytearray(), True, False, 0, 0]
        elif api == "ReadFile":
            h = handle(before, "hFile")
            if not successful:
                continue
            count = number(field(e, "lpNumberOfBytesRead"))
            data = output_bytes(e, "data", count) if count is not None and 0 <= count <= 4096 else None
            candidate = opens.get((pid, h))
            if candidate is None:
                # Never assign a read to level.txt solely from an unmatched handle.
                unbound_reads += 1
                continue
            candidate[4] += 1
            if data is not None and len(candidate[1]) + len(data) <= 65536:
                candidate[1].extend(data)
            else:
                candidate[5] += 1
        elif api == "CloseHandle" and successful:
            candidate = opens.pop((pid, handle(before, "hObject")), None)
            if candidate is not None:
                candidate[3] = True
                candidates.append(candidate)
        elif api == "WriteFile":
            target = (pid, handle(before, "hFile"))
            tx = number(field(e, "lpNumberOfBytesWritten"))
            request = number(field(before, "nNumberOfBytesToWrite"))
            payload = output_bytes(before, "data", request) if request is not None and 0 <= request <= 4096 else None
            if tx is not None and tx >= 0 and successful:
                written[target] += tx
            if not successful or tx is None or payload is None or not 0 <= tx <= len(payload):
                write_issues[target] += 1
            else:
                write_groups[target].extend(payload[:tx])

    candidates.extend(opens.values())
    map_rows = [map_stats(*values) for values in candidates]
    map_matches = [m for m in map_rows if m["identification"] != "unobserved"]
    # Two equal candidate streams would not identify a unique opened file.
    by_path = [m for m in map_matches if m["identification"] == "path"]
    map_evidence = (by_path or map_matches)[0] if (
        len(by_path) == 1 or (not by_path and len(map_matches) == 1)
    ) else map_stats(False, b"", False, False, 0, 0)
    map_evidence["candidates"] = len(map_matches)
    map_evidence["unattributed_read_calls"] = unbound_reads

    integrity = inspect["integrity"]
    indexes = {"matches_scan", "absent", "mismatch"}
    levels = {"Complete", "Degraded", "Lost", "Unknown", "Invalid", None}
    i = {
        k: integrity[k] if integrity[k] in levels else None
        for k in ("event_integrity", "capture_coverage", "semantic_completeness")
    }
    for k in ("degraded_events", "dropped_payload_events", "dropped_payload_bytes", "missing_blob_refs", "total_loss_count"):
        i[k] = number(integrity[k])
    i["finalized_cleanly"] = integrity["finalized_cleanly"] is True
    i["recovery_issue_count"] = len(integrity["recovery_issues"])
    i["index"] = integrity["index"] if integrity["index"] in indexes else None
    i["unpaired_allowlisted_calls"] = unpaired + len(pending)
    i["global_order_present"] = globally_ordered
    i["ignored_events"] = len(trace_rows) - len(rows)
    i["event_total_matches_export"] = number(inspect["events"]) == len(trace_rows)
    clean = (
        i["event_integrity"] == "Complete" and i["total_loss_count"] == 0
        and i["finalized_cleanly"] and i["index"] == "matches_scan"
        and not any(i[k] for k in ("recovery_issue_count", "unpaired_allowlisted_calls", "ignored_events"))
        and i["event_total_matches_export"]
    )
    renders = [bytes(value) for target, value in write_groups.items()
               if target[1] is not None and not write_issues[target] and written[target] == len(value)
               and bytes(value) == baseline]
    x = {
        "allowlisted_calls": {name: dict(c) for name, c in counts.items()},
        "integrity": i, "event_count": len(trace_rows), "level_map": map_evidence,
        "recorded_render": {
            "write_bytes_reported": sum(written.values()),
            "write_bytes_captured": sum(map(len, write_groups.values())),
            "incomplete_write_payloads": sum(write_issues.values()),
            "uniquely_matches_native_stdout": globally_ordered and len(renders) == 1 and clean,
        },
    }
    return x, clean

def run(args, cwd, timeout=120):
    # Capture/target do not inherit GitHub tokens or arbitrary environment keys.
    safe = {k: os.environ[k] for k in ("SystemRoot", "WINDIR", "PATH", "TEMP", "TMP") if k in os.environ}
    return subprocess.run([str(a) for a in args], cwd=cwd, env=safe, timeout=timeout, capture_output=True, check=False)

def pilot(report, fixture, cli, dll, work):
    report["status"] = "fixture_integrity_failed"
    data = load_fixtures(fixture)
    base = work / "baseline"
    rec = work / "recorded"
    for dest in (base, rec):
        dest.mkdir()
        for name, value in data.items():
            (dest / name).write_bytes(value)
    report["status"] = "baseline_failed"
    control = run([base / "sokoban.exe"], base)
    report["baseline"] = {
        "exit": control.returncode, "stdout_bytes": len(control.stdout),
        "stdout_sha256": digest(control.stdout), "win_markers": control.stdout.count(b"You win!"),
        "sake_stdout_hash_matches": digest(control.stdout) == SAKE_RENDER,
    }
    if control.returncode or report["baseline"]["win_markers"] != 1:
        return False
    report["status"] = "capture_failed"
    trace = work / "capture.trace"
    # No attach, child capture, runtime API recording, or module overrides.
    capture = run([cli, "capture", "--dll", dll, "--mode", "filtered", "--order=global",
                   "--timeout", "30", "--output", trace,
                   *[part for api in APIS for part in ("--api", api)], "--", rec / "sokoban.exe"], rec)
    marker = re.search(rb"(?m)^captured: ", capture.stdout)
    code = re.search(rb"(?m)^target exit code: (-?\d+) \(0x[0-9a-fA-F]+\)\r?$", capture.stdout)
    render = capture.stdout[:marker.start()] if marker else b""
    report["capture"] = {
        "exit": capture.returncode, "target_exit": int(code[1]) if code else None,
        "stdout_bytes": len(render), "stdout_sha256": digest(render), "stdout_win_markers": render.count(b"You win!"),
        "stdout_byte_match": bool(render) and render == control.stdout,
        "trace_bytes": trace.stat().st_size if trace.exists() else 0,
    }
    # Preserve bounded diagnostic aggregate even if exit 2 reported trace degradation.
    if not 0 < report["capture"]["trace_bytes"] <= 8 * 1024 * 1024:
        return False
    report["status"] = "inspect_failed"
    inspect = run([cli, "inspect", trace, "--json"], rec)
    if not inspect.stdout or len(inspect.stdout) > 2 * 1024 * 1024:
        return False
    report["status"] = "export_failed"
    export = work / "events.jsonl"
    result = run([cli, "export", trace, "--format", "jsonl", "--output", export], rec)
    if result.returncode or not export.is_file() or export.stat().st_size > 8 * 1024 * 1024:
        return False
    report["status"] = "trace_summary_failed"
    with export.open(encoding="utf-8") as stream:
        rows = [json.loads(line) for line in stream]
    report["trace"], clean = observed(rows, json.loads(inspect.stdout), control.stdout)
    clean_render = report["capture"]["stdout_byte_match"] or report["trace"]["recorded_render"]["uniquely_matches_native_stdout"]
    clean_capture = capture.returncode == 0 and report["capture"]["target_exit"] == 0 and clean and bool(rows)
    map_report = report["trace"]["level_map"]
    clean_map = map_report["exact_fixture_bytes"] and map_report["close_observed"]
    report["status"] = ("verified" if clean_capture and clean_render and clean_map else
                        "partial" if clean_capture and clean_render else "capture_comparison_failed")
    return report["status"] == "verified"

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin-dir", type=Path, required=True)
    p.add_argument("--summary", type=Path, required=True)
    p.add_argument("--runner-commit", required=True)
    p.add_argument("--self-test-fixture", action="store_true")
    args = p.parse_args()
    if not re.fullmatch(r"[0-9a-f]{40}", args.runner_commit):
        p.error("runner commit must be a pinned Git object ID")
    fixture = Path(__file__).resolve().parent / "fixture"
    if args.self_test_fixture:
        load_fixtures(fixture)
        return True
    if os.name != "nt":
        p.error("the actual capture pilot requires native Windows")
    version = platform.version()
    report = {
        "schema": 1, "game_commit": GAME_COMMIT, "recorder_commit": args.runner_commit,
        "windows_version": version if re.fullmatch(r"\d+\.\d+\.\d+(?:\.\d+)?", version) else None,
        "target_arch": "i686", "environment": "GitHub-hosted Windows x64 / WoW64",
        "fixture": {name: {"bytes": count, "sha256": h} for name, (count,h) in FIXTURES.items()},
        "status": "not_run",
    }
    ok = False
    try:
        with tempfile.TemporaryDirectory(prefix="shirusu-sokoban-") as temp:
            bin_dir = args.bin_dir.resolve()
            ok = pilot(report, fixture, bin_dir / "shirusu.exe", bin_dir / "shirusu_agent_dll.dll", Path(temp))
    except subprocess.TimeoutExpired:
        report["timed_out"] = True
    except (OSError, ValueError, KeyError, TypeError):
        pass  # Output the bounded phase label, never raw data or paths from an exception.
    args.summary.parent.mkdir(parents=True, exist_ok=True)
    args.summary.write_text(json.dumps(report, sort_keys=True, indent=2) + "\n", encoding="utf-8")
    print(f'Sokoban pilot: {report["status"]}')
    return ok

if __name__ == "__main__":
    raise SystemExit(0 if main() else 1)
