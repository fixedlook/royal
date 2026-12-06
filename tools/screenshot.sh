#!/bin/sh
# Render UI screenshots on Linux (headless) for design review.
#   ./tools/screenshot.sh [outdir]
set -eu
cd "$(dirname "$0")/.."

OUT="${1:-.artifacts/shots}"
CC="${ZIG:-./tools/zig}"
mkdir -p build "$OUT"

"$CC" cc -std=c11 -Isrc -O1 -o build/shot \
    src/shot_linux.c src/assets.c src/app.c src/draw.c src/theme.c \
    src/ui.c src/ui_shell.c src/ui_panels.c src/data.c src/asset_data.c \
    src/zlib_impl.c src/updater.c src/updater_stub.c -lm

./build/shot "$OUT"

# Interaction regression test: stills cannot prove anything is clickable.
"$CC" cc -std=c11 -Isrc -O1 -o build/itest \
    src/interaction_test_linux.c src/assets.c src/app.c src/draw.c src/theme.c \
    src/ui.c src/ui_shell.c src/ui_panels.c src/data.c src/asset_data.c \
    src/zlib_impl.c src/updater.c src/updater_stub.c -lm
./build/itest
