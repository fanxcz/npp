#!/bin/sh
set -eu
cd "$(dirname "$0")"
g++ -std=c++23 -Wall -Wextra -Werror -O2 main.cpp -o coreforge
if command -v x86_64-w64-mingw32-g++ >/dev/null; then
  x86_64-w64-mingw32-g++ -std=c++23 -O2 -static -DCF_WINDOWS main.cpp -nostdlib -Wl,-e,start -lkernel32 -o CoreForge.exe
else
  temp=$(mktemp -d)
  trap 'rm -rf "$temp"' EXIT
  g++ -std=c++23 -O2 -DCF_WINDOWS -mabi=ms -fno-pie -ffreestanding -fno-exceptions -fno-stack-protector -fno-asynchronous-unwind-tables -fno-rtti -fno-unwind-tables -mno-red-zone -c main.cpp -o "$temp/main.o"
  python3 pe.py "$temp"
fi
