#!/bin/sh
# Build Royal for Windows with zig cc (works on Linux, macOS and Windows).
#
#   ./build.sh            -> build/Royal.exe (release)
#   ./build.sh debug      -> unstripped build with symbols
#
# Set ZIG=/path/to/zig to use a specific compiler; the default wrapper is
# tools/zig, which falls back to `python -m ziglang` when zig is not on PATH.
set -eu
cd "$(dirname "$0")"

MODE="${1:-release}"
CC="${ZIG:-./tools/zig}"

if ! "$CC" version >/dev/null 2>&1; then
    echo "error: zig not found. Install it (pip install ziglang) or set ZIG=/path/to/zig" >&2
    exit 1
fi

mkdir -p build

SOURCES="src/main.c src/app.c src/assets.c src/draw.c src/theme.c src/ui.c src/ui_shell.c src/ui_panels.c src/data.c src/asset_data.c src/platform_win32.c src/dwrite_glyph.c src/zlib_impl.c src/bmp.c src/updater.c src/updater_stub.c src/royal.rc"

CFLAGS="-std=c11 -target x86_64-windows-gnu -Isrc -I."
if [ "$MODE" = "debug" ]; then
    CFLAGS="$CFLAGS -g -O0"
else
    CFLAGS="$CFLAGS -O2 -fno-ident -ffunction-sections -fdata-sections"
fi

echo ">> compiling Royal ($MODE)"
# shellcheck disable=SC2086
"$CC" cc $CFLAGS $SOURCES \
    -o build/Royal.exe \
    -Wl,--subsystem,windows \
    -Wl,--gc-sections \
    -Wl,--stack,8388608 \
    -luser32 -lgdi32 -ldwmapi -ldwrite -lshell32 -lole32 -lwinhttp -luuid

echo ">> done"
ls -la build/Royal.exe

# The manifest is the only thing that tells Windows the app is DPI-aware before
# it starts. Without it the OS may stretch a 96-DPI surface to a scaled display,
# which blurs text, borders and icons together -- and only above 100%, so it is
# easy to miss. Verify it in the actual binary, not in the source.
python3 tools/check_dpi_manifest.py build/Royal.exe
python3 tools/check_text_backend.py build/Royal.exe
