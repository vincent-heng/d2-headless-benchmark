#!/bin/bash
# usage: density.sh <seconds> "<processes> <games per process>" ...
# Runs run_bench.sh once per configuration and prints one summary line per configuration:
#   frames/s/game: mean over the processes of each process's frames/s/game (unweighted)
#   passes/s:      mean over the processes; cpu_total and rss_total: sums over the processes
#   runs_ok, bad and the failure counters: sums; avg_run: mean of the processes' avg_run
#   dead: processes that printed no [bench] line
set -euo pipefail
[ $# -ge 2 ] || { sed -n '2,8p' "$0" >&2; exit 2; }
ROOT=$(cd "$(dirname "$0")/.." && pwd)
O=$(mktemp)
trap 'rm -f "$O"' EXIT
S=$1; shift
for cfg in "$@"; do
  read -r P N <<< "$cfg"
  "$ROOT/scripts/run_bench.sh" "$P" "$N" "$S" > "$O" 2>&1 || true
  awk -v P="$P" -v N="$N" '
    /^\[bench\]/ {
      np++
      for (i = 2; i <= NF; i++) {
        split($i, a, "="); v = a[2]; gsub(/[%sMB]/, "", v)
        if (a[1] == "cpu") cpu += v; else if (a[1] == "rss") rss += v
        else if (a[1] == "runs_ok") ok += v; else if (a[1] == "bad") bad += v
        else if (a[1] == "connect_err") ce += v; else if (a[1] == "send_err") se += v
        else if (a[1] == "delivery_err") de += v; else if (a[1] == "move_timeout") mt += v
        else if (a[1] == "stuck") st += v; else if (a[1] == "frames/s/game") fr += v
        else if (a[1] == "passes/s") ps += v; else if (a[1] == "avg_run") ar += v
        else if (a[1] == "rr" && v != 0) rrbad++
      }
    }
    /produced no result/ { dead++ }
    END {
      printf "procs=%d games/proc=%d total_games=%d reporting=%d dead=%d frames/s/game=%.1f passes/s=%.1f cpu_total=%.0f%% rss_total=%.0fMB runs_ok=%d bad=%d (connect=%d send=%d delivery=%d move_timeout=%d stuck=%d) avg_run=%.2fs rr_err=%d\n",
        P, N, P * N, np, dead, np ? fr / np : 0, np ? ps / np : 0, cpu, rss, ok, bad, ce, se, de, mt, st, np ? ar / np : 0, rrbad
    }' "$O"
done
