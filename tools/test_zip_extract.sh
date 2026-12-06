#!/bin/sh
# Exercises the updater's zip reader against a real release-shaped archive.
#
# The Windows updater cannot run in this harness, and the v0.3.7 failure was
# exactly a wrong-file bug in the install step, so this covers the part that
# turns a downloaded archive into the exe that gets swapped in.
set -eu
cd "$(dirname "$0")/.."

CC="${ZIG:-./tools/zig}"
OUT="${TMPDIR:-/tmp}/royal-ziptest"

rm -rf "$OUT"; mkdir -p "$OUT"
# Build a fixture with the same shape as the release asset.
cp build/Royal.exe "$OUT/Royal.exe"
( cd "$OUT" && zip -9 -q Royal-windows-x64.zip Royal.exe )

"$CC" cc -std=c11 -O1 -Isrc -I. -o "$OUT/t" tools/tests/zip_extract_test.c src/zlib_impl.c -lm
"$OUT/t" "$OUT/Royal-windows-x64.zip" "$OUT/Royal.exe"
