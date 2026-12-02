#!/usr/bin/env bash
# AETHER // Build script
# ---------------------------------------------------------------------------
# Compiles the four game sources into a single, standalone Aether.exe
# (Raylib + MinGW runtime statically linked; only Windows system DLLs needed).
#
# Run from an MSYS2 UCRT64 shell:
#     ./build.sh
#
# Requirements:
#   - g++ (x86_64-w64-mingw32, MSYS2 UCRT64)
#   - raylib-6.0_win64_mingw-w64/ folder with include/ and lib/ next to this script
#   - city.vert, city.frag, postprocess.frag and assets/ must stay next to Aether.exe at runtime
#     (main.cpp loads them by relative path)
#
# Output: ./Aether.exe  (the only .exe produced; .o files are cleaned up)

set -euo pipefail

# Always build from the folder this script lives in, wherever it's called from
cd "$(dirname "$0")"

RAYLIB_DIR="./raylib-6.0_win64_mingw-w64"

# --- sanity checks ---------------------------------------------------------
if ! command -v g++ >/dev/null 2>&1; then
    echo "error: g++ not found. Run this from an MSYS2 UCRT64 shell." >&2
    exit 1
fi

for src in main.cpp HorrorEngine.cpp MysteryDatabase.cpp SystemOS.cpp; do
    if [[ ! -f "$src" ]]; then
        echo "error: missing source file: $src" >&2
        exit 1
    fi
done

if [[ ! -f "$RAYLIB_DIR/include/raylib.h" || ! -f "$RAYLIB_DIR/lib/libraylib.a" ]]; then
    echo "error: raylib not found under $RAYLIB_DIR (expected include/raylib.h and lib/libraylib.a)" >&2
    exit 1
fi

# --- clean previous build artifacts ----------------------------------------
rm -f *.o Aether.exe

# --- compile + link (single step) -------------------------------------------
# Library order matters: archives must come after the objects that use them,
# and the Windows system libraries go last, before -mwindows.
echo "Building Aether.exe..."
g++ -std=c++17 \
    main.cpp HorrorEngine.cpp MysteryDatabase.cpp SystemOS.cpp \
    -o Aether.exe \
    -I"$RAYLIB_DIR/include" \
    -L"$RAYLIB_DIR/lib" \
    -lraylib -lopengl32 -lgdi32 -lwinmm -lole32 \
    -mwindows -static

# --- clean intermediates + verify -------------------------------------------
rm -f *.o

if [[ ! -f Aether.exe ]]; then
    echo "error: build finished but Aether.exe was not produced" >&2
    exit 1
fi

# The project must contain exactly one .exe
exe_count=$(ls -1 *.exe 2>/dev/null | wc -l)
if [[ "$exe_count" -ne 1 ]]; then
    echo "error: expected exactly 1 .exe file, found $exe_count" >&2
    exit 1
fi

echo "Build OK:"
ls -lh Aether.exe
file Aether.exe
echo "Run it with:  ./Aether.exe   (keep assets/ and the three shader files next to it)"
