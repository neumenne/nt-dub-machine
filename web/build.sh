#!/bin/sh
# Builds web/dist/nt_dub_machine.wasm from the unchanged plug-in sources (Source/Plugin.cpp,
# included by web/src/nt_web_host.cpp) with Emscripten. No Emscripten JS glue is used: the
# module is a standalone .wasm that web/dsp-core.js instantiates (in the AudioWorklet, in an
# OfflineAudioContext and in node for web/test/smoke.mjs).
#
# Needs emsdk, e.g.:
#   EMSDK_PYTHON=$(~/.local/bin/uv python find 3.12) . ~/emsdk/emsdk_env.sh && sh web/build.sh
set -eu
cd "$(dirname "$0")"
command -v emcc >/dev/null 2>&1 || {
    echo "emcc not found: activate emsdk first (source ~/emsdk/emsdk_env.sh)" >&2
    exit 1
}
mkdir -p dist
# Same language level as the device build (-std=c++11, no exceptions, no RTTI); -O2 for wasm.
# The two -Wno flags are the ones Tests/run.sh uses for the designated initialisers in main.cpp.
OBJ=${OBJ_DIR:-obj}   # intermediates, web/obj/ (ignored by git)
mkdir -p "$OBJ"
emcc -O2 -c src/nt_globals.c -o "$OBJ/nt_globals.o"
emcc -std=c++11 -O2 -fno-exceptions -fno-rtti \
    -Wno-c99-designator -Wno-reorder-init-list \
    -I../Vendor -c src/nt_web_host.cpp -o "$OBJ/nt_web_host.o"
emcc -O2 "$OBJ/nt_globals.o" "$OBJ/nt_web_host.o" \
    --no-entry \
    -sSTANDALONE_WASM=1 \
    -sWASM=1 \
    -sINITIAL_MEMORY=33554432 \
    -sALLOW_MEMORY_GROWTH=0 \
    -sSTACK_SIZE=262144 \
    -sFILESYSTEM=0 \
    -o dist/nt_dub_machine.wasm
ls -l dist/nt_dub_machine.wasm
