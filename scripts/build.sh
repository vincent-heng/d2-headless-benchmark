#!/bin/bash
# Builds build/bench against the pinned Redivivus library (Linux or WSL). Run scripts/build_redivivus.sh first.
# Overrides: REDIVIVUS_SRC, REDIVIVUS_BUILD (as in build_redivivus.sh), CXX (default clang++).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
RV=${REDIVIVUS_SRC:-$ROOT/third_party/redivivus}
RB=${REDIVIVUS_BUILD:-$ROOT/build/redivivus}
CXX=${CXX:-clang++}
LIB=$RB/libredivivus_server.a
[ -f "$LIB" ] || { echo "missing $LIB: run scripts/build_redivivus.sh first" >&2; exit 1; }
mkdir -p "$ROOT/build"
cd "$ROOT/build"

# engine_reads.cpp includes engine headers, so it is compiled with the exact command of the engine's
# own ServerApi.cpp rule (compiler, defines, include paths), minus its input, output and dependency flags.
COMMANDS=$(cd "$RB" && ninja -t commands redivivus_server_objs)
RULE=$(grep -m1 'ServerApi\.cpp' <<< "$COMMANDS" || true)
if [ -z "$RULE" ]; then
  echo "could not find the ServerApi.cpp compile rule in $RB: is it a build of the pinned Redivivus commit?" >&2
  exit 1
fi
ENGINE_CXX=$(echo "$RULE" | sed -E 's# -MD -MT [^ ]+ -MF [^ ]+##; s# -o [^ ]+##; s# -c [^ ]+##')
# The engine headers use offsetof on non-standard-layout types; those warnings are expected.
eval "$ENGINE_CXX -Wno-invalid-offsetof -I\"$RV\" -I\"$ROOT/src\" -c \"$ROOT/src/engine_reads.cpp\" -o engine_reads.o"

FLAGS=(-std=c++17 -O1 -g -Wall -Wextra -I"$ROOT/src" -I"$RV/Redivivus/Server/include")
"$CXX" "${FLAGS[@]}" -c "$ROOT/src/bench.cpp" -o bench.o
"$CXX" "${FLAGS[@]}" -c "$ROOT/src/bench_config.cpp" -o bench_config.o
"$CXX" bench.o bench_config.o engine_reads.o "$LIB" -lstdc++ -lm -lpthread -ldl -o bench
ls -la bench
