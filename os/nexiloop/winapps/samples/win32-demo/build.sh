#!/bin/sh
# Builds the plain Win32 sample (the compat CI fixture) with mingw-w64 (gcc-mingw-w64-x86-64).
set -e
cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -O2 -mwindows win32-demo.c -o "${1:-NexiloopWin32Demo.exe}" -luser32 -lgdi32
