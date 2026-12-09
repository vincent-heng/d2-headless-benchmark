#!/bin/bash
# usage: density.sh <seconds> "<procs> <games>" ...   (WSL)
# Runs run_bench.sh for each configuration and prints one summary line per configuration.
ROOT=$(cd "$(dirname "$0")/.." && pwd); O=$(mktemp)
S=$1; shift
for cfg in "$@"; do
  set -- $cfg
  "$ROOT/scripts/run_bench.sh" $1 $2 $S > $O 2>&1
  awk -v P=$1 -v N=$2 '
    /^\[bench\]/ { np++; for (i = 1; i <= NF; i++) { split($i, a, "="); v = a[2]; gsub(/[%sMB]/, "", v);
      if (a[1] == "cpu") cpu += v; if (a[1] == "rss") rss += v; if (a[1] == "runs_ok") ok += v; if (a[1] == "bad") bad += v;
      if (a[1] == "frames/s/game") { fr += v; nf++ } if (a[1] == "passes/s") ps += v; if (a[1] == "avg_run") ar += v; if (a[1] == "rr" && v != 0) rrbad++ } }
    /produced no result/ { dead++ }
    END { printf "procs=%d games/proc=%d total_games=%d reporting=%d dead=%d frames/s/game(avg)=%.1f passes/s(avg)=%.1f cpu_total=%.0f%% rss_total=%.0fMB runs_ok=%d bad=%d avg_run=%.2fs rr_err=%d\n",
      P, N, P * N, np, dead, nf ? fr / nf : 0, np ? ps / np : 0, cpu, rss, ok, bad, np ? ar / np : 0, rrbad }' $O
done
