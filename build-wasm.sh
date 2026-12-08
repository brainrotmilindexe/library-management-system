#!/usr/bin/env bash
#
# Build the C library management core into public/library.js + library.wasm.
#
# Requirements: Emscripten SDK (emcc) on PATH, or EMSDK pointing at an
# installed SDK.  Install once with:
#   git clone https://github.com/emscripten-core/emsdk.git
#   cd emsdk && ./emsdk install latest && ./emsdk activate latest
#   source ./emsdk_env.sh
#
set -euo pipefail
cd "$(dirname "$0")"

if ! command -v emcc >/dev/null 2>&1; then
  if [ -n "${EMSDK:-}" ] && [ -f "${EMSDK}/emsdk_env.sh" ]; then
    # shellcheck disable=SC1090
    source "${EMSDK}/emsdk_env.sh" >/dev/null 2>&1
  fi
fi
if ! command -v emcc >/dev/null 2>&1; then
  echo "emcc not found. Install the Emscripten SDK and try again (see README.md)." >&2
  exit 1
fi

mkdir -p public

# Emscripten ships the IndexedDB filesystem as an opt-in JS library that
# must be passed explicitly (libfs.js only enables it when present).
EMCC_DIR="$(cd "$(dirname "$(command -v emcc)")" && pwd -P)"
IDBFS_JS="${EMCC_DIR}/src/lib/libidbfs.js"
if [ ! -f "${IDBFS_JS}" ]; then
  IDBFS_JS="$(dirname "$(readlink -f "$(command -v emcc)")")/src/lib/libidbfs.js"
fi
if [ ! -f "${IDBFS_JS}" ]; then
  echo "Could not locate Emscripten's libidbfs.js next to emcc (looked at ${EMCC_DIR})." >&2
  exit 1
fi

emcc src/*.c \
  -Iinclude \
  -O2 \
  --no-entry \
  -sMODULARIZE=1 \
  -sEXPORT_ES6=1 \
  -sEXPORT_NAME=createLibraryModule \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINITIAL_MEMORY=33554432 \
  -sSTACK_SIZE=5242880 \
  -sENVIRONMENT=web \
  -sFORCE_FILESYSTEM=1 \
  --js-library="${IDBFS_JS}" \
  --js-library=web/idbfs_glue.js \
  -sEXPORTED_FUNCTIONS='["_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["ccall","cwrap","UTF8ToString","stringToNewUTF8","FS"]' \
  -sASSERTIONS=0 \
  -o public/library.js

echo "Built public/library.js and public/library.wasm"
ls -lh public/library.js public/library.wasm
