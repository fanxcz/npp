#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export NPP_STUDIO_ROOT="$PWD"
if [[ -z "${NPP_COMPILER:-}" ]]; then
    if [[ -x "$PWD/build/npp" ]]; then
        export NPP_COMPILER="$PWD/build/npp"
    else
        export NPP_COMPILER="$(command -v npp)"
    fi
fi
"$NPP_COMPILER" check studio/main.npp
"$NPP_COMPILER" build studio/main.npp --backend llvm -o studio/NppStudio
exec studio/NppStudio
