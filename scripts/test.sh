#!/bin/bash
# Unit tests that need neither the engine nor game files (also run in CI).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CXX=${CXX:-clang++}
OUT=$ROOT/build/tests
mkdir -p "$OUT"
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$ROOT/src" \
  "$ROOT/tests/unit_tests.cpp" "$ROOT/src/bench_config.cpp" -o "$OUT/unit_tests"
"$OUT/unit_tests"
