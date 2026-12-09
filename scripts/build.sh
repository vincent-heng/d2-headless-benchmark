#!/bin/bash
# Builds build/bench against the pinned Redivivus library (Linux / WSL). Run scripts/build_redivivus.sh first.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
RV=${REDIVIVUS_SRC:-$ROOT/third_party/redivivus}; RB=${REDIVIVUS_BUILD:-$RV/build-linux}
LIB=$RB/libredivivus_server.a; [ -f "$LIB" ] || { echo "missing $LIB" >&2; exit 1; }
mkdir -p "$ROOT/build"; cd "$ROOT/build"
CMD=$(cd "$RB" && ninja -t commands redivivus_server_objs | grep 'ServerApi.cpp' | head -1)
FLAGS=$(echo "$CMD" | sed -E 's# -MD -MT [^ ]+ -MF [^ ]+##; s# -o [^ ]+##; s# -c [^ ]+##')
eval "$FLAGS -I$RV -c $ROOT/src/posread.cpp -o posread.o"
clang++ -std=c++17 -O1 -g -c "$ROOT/src/bench.cpp" -I"$RV/Redivivus/Server/include" -o bench.o
clang++ bench.o posread.o "$LIB" -lstdc++ -lm -lpthread -ldl -o bench
ls -la bench
