#!/bin/bash
# usage: run_bench.sh <processes> <games per process> <seconds> [VAR=value ...]
# Runs <processes> bench processes in parallel, on ports BENCH_BASE_PORT+1 .. BENCH_BASE_PORT+<processes>
# (default base 4100), prints each process's [bench] line, and reports processes that printed none.
# Extra VAR=value arguments are passed to every process (for example BENCH_FPS=1000 BENCH_PUMP=1).
# BENCH_LINES=<file> also saves the [bench] lines to that file. Needs D2_MPQ_DIR (your own 1.14d folder).
set -euo pipefail
[ $# -ge 3 ] || { sed -n '2,7p' "$0" >&2; exit 2; }
P=$1; N=$2; S=$3; shift 3
for v in "$P" "$N" "$S"; do
  [[ $v =~ ^[1-9][0-9]*$ ]] || { echo "run_bench.sh: <processes> <games per process> <seconds> must be positive integers" >&2; exit 2; }
done
ROOT=$(cd "$(dirname "$0")/.." && pwd)
: "${D2_MPQ_DIR:?set D2_MPQ_DIR to your own Diablo II 1.14d folder}"
[ -x "$ROOT/build/bench" ] || { echo "missing build/bench: run scripts/build.sh first" >&2; exit 2; }
BASE=${BENCH_BASE_PORT:-4100}
export D2_MPQ_DIR BENCH_D2S=${BENCH_D2S:-$ROOT/saves/Barbarian.d2s}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
for i in $(seq 1 "$P"); do
  env "$@" BENCH_N="$N" BENCH_SECONDS="$S" BENCH_PORT=$((BASE + i)) "$ROOT/build/bench" > "$T/bench_$i.log" 2>&1 &
done
wait || true
grep -h "^\[bench\]" "$T"/bench_*.log | tee "$T/lines.txt" || true
for i in $(seq 1 "$P"); do
  grep -q "^\[bench\]" "$T/bench_$i.log" || { echo "PROCESS $i produced no result:"; tail -3 "$T/bench_$i.log"; }
done
if [ -n "${BENCH_LINES:-}" ]; then cp "$T/lines.txt" "$BENCH_LINES"; fi
