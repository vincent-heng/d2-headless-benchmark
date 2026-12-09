#!/bin/bash
# Unit tests that need neither the engine nor game files (also run in CI): C++ unit tests, then the
# kills scenario's tests (measure tool, report and summary scripts, argument checks).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
CXX=${CXX:-clang++}
OUT=$ROOT/build/tests
mkdir -p "$OUT"
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$ROOT/src" \
  "$ROOT/tests/unit_tests.cpp" "$ROOT/src/bench_config.cpp" "$ROOT/src/measure_report.cpp" -o "$OUT/unit_tests"
"$OUT/unit_tests"
# The measure tool is built without sanitizers: it forks and is timed, as it is in a real run.
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror -I"$ROOT/src" "$ROOT/src/measure.cpp" "$ROOT/src/measure_report.cpp" -o "$OUT/measure"
"$ROOT/tests/kills_test.sh" "$OUT/measure"
