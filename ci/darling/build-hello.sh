#!/usr/bin/env bash
# Builds Hello.app: a real x86_64 Mach-O hello world (hello.c), compiled with clang for macOS 11 and
# linked by ld64.lld against Darling's own libSystem (from the darling-system/-core debs, as syslibroot).
#   ci/darling/build-hello.sh <extracted darling debs root> <out dir>
set -Eeuo pipefail
ROOT="${1:?extracted darling-core + darling-system}"; OUT="${2:?out dir}"; HERE="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$OUT/Hello.app/Contents/MacOS"
clang -target x86_64-apple-macos11 -c "$HERE/hello.c" -o "$OUT/hello.o"
ld64.lld-19 -arch x86_64 -platform_version macos 11.0 11.0 -syslibroot "$ROOT/usr/libexec/darling" -lSystem \
  -o "$OUT/Hello.app/Contents/MacOS/Hello" "$OUT/hello.o"
printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' '<plist version="1.0"><dict>' \
  '<key>CFBundleExecutable</key><string>Hello</string>' '<key>CFBundleIdentifier</key><string>org.nexiloop.hello</string>' \
  '<key>CFBundleName</key><string>Hello</string>' '<key>CFBundlePackageType</key><string>APPL</string>' \
  '</dict></plist>' > "$OUT/Hello.app/Contents/Info.plist"
file "$OUT/Hello.app/Contents/MacOS/Hello"
