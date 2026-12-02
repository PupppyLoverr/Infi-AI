#!/bin/sh
# Builds the DirectX sample with mingw-w64 (gcc-mingw-w64-x86-64).
set -e
cd "$(dirname "$0")"
out=${1:-d3d11-cube.exe}
echo '1 ICON "d3d11-cube.ico"' > res.rc
x86_64-w64-mingw32-windres res.rc -O coff -o res.o
x86_64-w64-mingw32-gcc -O2 -mwindows d3d11-cube.c res.o -o "$out" -ld3d11 -ldxgi -ld3dcompiler_47 -luuid -lgdi32
rm -f res.o res.rc
