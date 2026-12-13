#!/bin/bash
set -eu
cd "$(dirname "$0")"
python3 -c 'import tkinter,sys; assert sys.version_info >= (3,12), "Use Python 3.12+ with Tk"'
if ! command -v cmake >/dev/null; then
    python3 -m venv .studio-env
    .studio-env/bin/python -m pip install 'cmake>=3.20,<5'
    export PATH="$PWD/.studio-env/bin:$PATH"
fi
cmake -S . -B build -DNPP_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --target npp --parallel 2
python3 studio/test_lsp_live.py build/npp
python3 native/test_native.py build/npp
exec python3 studio/studio.py
