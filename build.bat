@echo off
REM Build Royal on Windows with zig (https://ziglang.org/download/).
REM Requires zig on PATH, or set ZIG=C:\path\to\zig.exe
setlocal
cd /d "%~dp0"

if "%ZIG%"=="" set ZIG=zig

"%ZIG%" version >nul 2>&1
if errorlevel 1 (
    echo error: zig not found. Install it from https://ziglang.org/download/ or set ZIG=path\to\zig.exe
    exit /b 1
)

if not exist build mkdir build

"%ZIG%" cc -std=c11 -target x86_64-windows-gnu -Isrc -I. -O2 -fno-ident ^
    src/main.c src/app.c src/assets.c src/draw.c src/theme.c src/ui.c ^
    src/ui_shell.c src/ui_panels.c src/data.c src/asset_data.c ^
    src/platform_win32.c src/zlib_impl.c src/bmp.c src/royal.rc ^
    -o build/Royal.exe -Wl,--subsystem,windows -Wl,--gc-sections -Wl,--stack,8388608 ^
    -luser32 -lgdi32 -ldwmapi -lshell32 -lole32

if errorlevel 1 exit /b 1
echo Built build\Royal.exe
endlocal
