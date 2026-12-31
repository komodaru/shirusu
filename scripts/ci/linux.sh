#!/usr/bin/env bash
# Linux CI: clippy / unit / PBT / loom. ローカルでも同じ手順を再現できる。
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="$HOME/.cargo/bin:$PATH"
# 構造の lint (レビューで決めたことが戻っていないか; crates/shirusu-lint)。各規則が退行で
# 発火することはその tests が cargo test --workspace で確かめる
cargo run -q -p shirusu-lint
# L03: 生成表の最新性検査。winmd は NuGet の固定版から取得する。
bash scripts/ci/fetch-winmd.sh
cargo run -q -p shirusu-metadata-gen -- --winmd target/winmd/Windows.Win32.winmd --com-catalog crates/shirusu-trace/src/com_catalog_generated.inc --check
cargo run -q -p shirusu-metadata-gen -- --winmd target/winmd/Windows.Win32.winmd --refresh-broad --check
cargo clippy --workspace --all-targets -- -D warnings
# unwrap / expect はテストでないコードに書かない (shirusu-lint の no-unwrap は syn で cfg(windows) の側も
# 見る; こちらは型で解決したマクロ展開の後を見る)。e2e/ はテストのハーネスなので外す
cargo clippy --workspace --exclude shirusu-e2e --lib --bins -- -D clippy::unwrap_used -D clippy::expect_used
test_log=$(mktemp)
trap 'rm -f "$test_log"' EXIT
cargo test --workspace --color never -- --format pretty 2>&1 | tee "$test_log"
cargo run -q -p shirusu-lint -- --test-log "$test_log"
cargo test -p shirusu-loom-tests --release

cargo run -q -p shirusu-metadata-gen -- --file-io-contracts --check

# Temporary #8 targeted mutation receipt. The ordinary Linux gates above run first.
if [[ "${GITHUB_EVENT_NAME:-}" == pull_request && "${GITHUB_REF:-}" == refs/pull/8/merge ]]; then
    python3 - <<'PY'
import ast
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path.cwd()
script = root / 'scripts/ci/review-mutations.py'
tree = ast.parse(script.read_text())
case_lists = [ast.literal_eval(node.value) for node in tree.body
              if isinstance(node, ast.Assign)
              and any(isinstance(t, ast.Name) and t.id == 'cases' for t in node.targets)]
assert len(case_lists) == 1
selected = [case for case in case_lists[0] if case[0] == 'failed_close']
assert len(selected) == 1
label, file, replacements, package, test, name = selected[0]
assert (file, replacements, package, test, name) == (
    'crates/shirusu-test/src/eval.rs', [('if n != 0)', 'if n == 0)')],
    'shirusu-probe', 'review_regressions', 'failed_or_unfinished_close')
print(subprocess.check_output(['rustc', '--version', '--verbose'], text=True), flush=True)
with tempfile.TemporaryDirectory(prefix='shirusu-failed-close-') as tmp:
    work = Path(tmp)
    for entry in ('crates', 'e2e'):
        shutil.copytree(root / entry, work / entry)
    for entry in ('Cargo.toml', 'Cargo.lock'):
        shutil.copy2(root / entry, work / entry)
    env = dict(os.environ, CARGO_TARGET_DIR=str(root / 'target/review-mutations'))
    command = ['timeout', '--kill-after=5s', '140s', 'cargo', 'test', '--offline',
               '-p', package, '--test', test, name]

    def run():
        result = subprocess.run(command, cwd=work, env=env, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        print(result.stdout, flush=True)
        return result

    baseline = run()
    assert baseline.returncode == 0 and '1 passed' in baseline.stdout
    assert 'failed_or_unfinished_close_does_not_satisfy_lifecycle_rule ... ok' in baseline.stdout
    path = work / file
    original = path.read_text()
    changed = original
    for old, new in replacements:
        assert changed.count(old) == 1
        changed = changed.replace(old, new)
    try:
        path.write_text(changed)
        result = run()
    finally:
        path.write_text(original)
    # A timeout, compiler error, or unrelated failure is not a mutation kill.
    assert result.returncode == 101
    assert 'test result: FAILED. 0 passed; 1 failed;' in result.stdout
    assert 'failed_or_unfinished_close_does_not_satisfy_lifecycle_rule ... FAILED' in result.stdout
    assert 'CloseHandle BOOL return 0' in result.stdout
    print('KILLED ' + label + ' (targeted #8 diagnostic only)', flush=True)
PY
fi
