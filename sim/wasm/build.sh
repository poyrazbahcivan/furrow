#!/usr/bin/env bash
# Build furrow.wasm with zig (clang + libc++ for wasm32-wasi). No emscripten needed.
set -euo pipefail
cd "$(dirname "$0")/../.."
OUT=${1:-site/sim/furrow.wasm}
mkdir -p "$(dirname "$OUT")"
export ZIG_GLOBAL_CACHE_DIR=${ZIG_GLOBAL_CACHE_DIR:-$PWD/.zig-cache} ZIG_LOCAL_CACHE_DIR=${ZIG_LOCAL_CACHE_DIR:-$PWD/.zig-cache}
ZIG=".venv/bin/python -m ziglang"
OBJ=$(mktemp -d)
trap 'rm -rf "$OBJ"' EXIT
for c in core/safety/furrow_safety.c core/safety/furrow_protocol.c; do
  $ZIG cc -target wasm32-wasi -O2 -std=c99 -DNDEBUG -Icore/safety -c "$c" -o "$OBJ/$(basename "$c" .c).o"
done
$ZIG c++ -target wasm32-wasi -mexec-model=reactor -O2 -std=c++17 -fno-exceptions -fno-rtti \
  -DJSON_NOEXCEPTION -DFURROW_NO_FILES -DNDEBUG \
  -Icore/include -Isim/include -Ithird_party -Ithird_party/clipper2/include -Icore/safety \
  -Wl,--strip-all \
  sim/wasm/furrow_wasm.cpp sim/src/sim.cpp sim/src/scenario_json.cpp \
  core/src/*.cpp third_party/clipper2/src/*.cpp "$OBJ"/*.o \
  -o "$OUT"
# The site loads the same loader the Node check uses.
[ "$OUT" = site/sim/furrow.wasm ] && cp sim/wasm/js/furrow.mjs site/sim/furrow.mjs
ls -l "$OUT" | awk '{print $5, $9}'
