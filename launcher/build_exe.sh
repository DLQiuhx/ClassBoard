#!/usr/bin/env bash
# 在 Linux 上用 mingw-w64 交叉编译 dist/ClassBoard.exe（Windows 10 x64）
# 依赖：x86_64-w64-mingw32-gcc / windres，并先跑过 tools/build_classboard.py
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
BUILD="${1:-/tmp/cb-exe-build}"

rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$HERE/launcher.c" "$HERE/embed.S" "$HERE/launcher.rc" "$HERE/classboard.ico" "$ROOT/dist/ClassBoard.html" "$BUILD/"
cd "$BUILD"

x86_64-w64-mingw32-windres launcher.rc -O coff -o res.o
x86_64-w64-mingw32-gcc -c embed.S -o embed.o
x86_64-w64-mingw32-gcc -O2 -s -municode -mwindows -D_WIN32_WINNT=0x0600 \
  launcher.c embed.o res.o -o ClassBoard.exe -lshell32 -lole32 -luser32 -lgdi32
x86_64-w64-mingw32-gcc -O2 -s -municode -mconsole -DCONSOLE_TEST -D_WIN32_WINNT=0x0600 \
  launcher.c embed.o res.o -o ClassBoard-test.exe -lshell32 -lole32 -luser32 -lgdi32

mkdir -p "$ROOT/dist"
cp ClassBoard.exe "$ROOT/dist/ClassBoard.exe"
echo "built: $ROOT/dist/ClassBoard.exe ($(stat -c%s "$ROOT/dist/ClassBoard.exe") bytes)"
