#!/usr/bin/env bash
# 在 Linux 上用 mingw-w64 交叉编译 ClassBoard.exe（Windows 10 x64）
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
BUILD="${1:-/tmp/cb-exe-build}"

rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$HERE/launcher.c" "$HERE/screenpen.c" "$HERE/screenpen.h" "$HERE/embed.S" "$HERE/launcher.rc" "$HERE/classboard.ico" "$ROOT/ClassBoard.html" "$BUILD/"
cd "$BUILD"

x86_64-w64-mingw32-windres launcher.rc -O coff -o res.o
x86_64-w64-mingw32-gcc -c embed.S -o embed.o
x86_64-w64-mingw32-gcc -O2 -s -municode -mwindows -D_WIN32_WINNT=0x0600 \
  launcher.c screenpen.c embed.o res.o -o ClassBoard.exe \
  -lshell32 -lole32 -luser32 -lgdi32 -lgdiplus -lmsimg32 -lm
x86_64-w64-mingw32-gcc -O2 -s -municode -mconsole -DCONSOLE_TEST -D_WIN32_WINNT=0x0600 \
  launcher.c screenpen.c embed.o res.o -o ClassBoard-test.exe \
  -lshell32 -lole32 -luser32 -lgdi32 -lgdiplus -lmsimg32 -lm

cp ClassBoard.exe "$ROOT/ClassBoard.exe"
echo "built: $ROOT/ClassBoard.exe ($(stat -c%s "$ROOT/ClassBoard.exe") bytes)"
