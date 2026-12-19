#!/usr/bin/env bash
set -euo pipefail

compiler="\${1:?usage: easyasm_backend_cli.sh /path/to/npp}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/main.npp" <<'NPP'
fn add(a: i64, b: i64) -> i64 {
    let sum = a + b
    return sum
}

fn main() -> i64 {
    let mut value = 0
    while value < 42 {
        value = value + 1
    }

    let mut sum = 0
    for i in 0..3 {
        sum = sum + i
    }

    if value == 42 {
        let text = "EasyASM backend"
        print(text)
        print(value)
    } else {
        print(false)
    }

    let flag = value == 42
    print(flag)
    print(sum)
    return add(value, 0)
}
NPP

"$compiler" check "$tmp/main.npp" --backend easyasm
"$compiler" build "$tmp/main.npp" -o "$tmp/app" \
    --backend easyasm --target x86_64-linux

set +e
output="$("$tmp/app")"
status=$?
set -e

printf '%s\n' "$output"
if [[ "$status" -ne 42 ]]; then
    echo "expected exit status 42, got $status" >&2
    exit 1
fi
if [[ "$output" != $'EasyASM backend\n42\ntrue\n3' ]]; then
    echo "unexpected runtime print output" >&2
    exit 1
fi

echo "N++ IR -> EasyASM -> ELF -> SysV calls/locals/loops/branches/strings/print verified"
