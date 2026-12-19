#!/usr/bin/env bash
set -euo pipefail

compiler="\${1:?usage: easyasm_backend_cli.sh /path/to/npp}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/main.npp" <<'NPP'
fn main() -> i64 {
    return 40 + 2;
}
NPP

"$compiler" build "$tmp/main.npp" -o "$tmp/app" \
    --backend easyasm --target x86_64-linux

set +e
"$tmp/app"
status=$?
set -e

if [[ "$status" -ne 42 ]]; then
    echo "expected EasyASM-built program to exit 42, got $status" >&2
    exit 1
fi

echo "N++ CLI -> EasyASM -> ELF -> execution verified"
