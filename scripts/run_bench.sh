#!/bin/bash
# usage: run_bench.sh <processes> <games per process> <seconds> [extra env...]
# Runs P bench processes in parallel on distinct ports, prints each line and the sum.
# Needs D2_MPQ_DIR = your own Diablo II 1.14d folder (not shipped).
P=$1; N=$2; S=$3; shift 3
ROOT=$(cd "$(dirname "$0")/.." && pwd)
: "${D2_MPQ_DIR:?set D2_MPQ_DIR to your own 1.14d folder}"
export D2_MPQ_DIR RD_D2S=${RD_D2S:-$ROOT/saves/Barbarian.d2s}
T=$(mktemp -d)
for i in $(seq 1 $P); do
  env "$@" RD_N=$N RD_SECONDS=$S RD_PORT=$((4100+i)) "$ROOT/build/bench" > $T/bench_$i.log 2>&1 &
done
wait
grep -h "^\[bench\]" $T/bench_*.log | tee $T/lines.txt
for i in $(seq 1 $P); do grep -q "^\[bench\]" $T/bench_$i.log || { echo "PROCESS $i produced no result:"; tail -3 $T/bench_$i.log; }; done
cp $T/lines.txt "${BENCH_LINES:-/dev/null}" 2>/dev/null; rm -rf "$T"
