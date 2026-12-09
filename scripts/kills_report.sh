#!/bin/bash
# usage: kills_report.sh <speed> <run> <seed> <target kills> <bot log> <measure report>
# Turns one kills run into one result line (run_kills.sh calls this; tests/kills_test.sh feeds it fixtures):
#   [kills] speed=x10 run=1 seed=12345 target=20 kills=20 ok=1 wall=13.4s cpu=1.9s cpu%=14.2 rss=19.2MB fail=none
# kills: from the bot's "[run] run 1/1 done: <n> kills" line, else the last "<k> of <n> kills" progress line, else 0.
# fail: none, timeout (killed after the time limit), crash (ended by a signal), bot_fail (non-zero exit or a
#   "[bot] FAIL" line; the reason follows as reason="..."), short (exit 0 but fewer kills than the target),
#   no_report (no measure report).
set -euo pipefail
[ $# -eq 6 ] || { sed -n '2,9p' "$0" >&2; exit 2; }
SPEED=$1 RUN=$2 SEED=$3 TARGET=$4 LOG=$5 REPORT=$6
if [ ! -s "$REPORT" ]; then
  echo "[kills] speed=$SPEED run=$RUN seed=$SEED target=$TARGET kills=0 ok=0 wall=0.0s cpu=0.0s cpu%=0.0 rss=0.0MB fail=no_report"
  exit 0
fi
REPORT_LINE=$(cat "$REPORT")
awk -v speed="$SPEED" -v run="$RUN" -v seed="$SEED" -v target="$TARGET" -v report="$REPORT_LINE" '
  BEGIN {
    n = split(report, tok, " ")
    for (i = 1; i <= n; i++) { split(tok[i], kv, "="); m[kv[1]] = kv[2] }
    kills = 0; botExit = -1; reason = ""
  }
  /^\[run\] run [0-9]+\/[0-9]+ done: [0-9]+ kills/ { for (i = 1; i <= NF; i++) if ($i == "done:") kills = $(i + 1) + 0 }
  /^\[run\] run [0-9]+\/[0-9]+: [0-9]+ of [0-9]+ kills/ { if ($4 + 0 > kills) kills = $4 + 0 }
  /^\[bot\] FAIL: / { if (reason == "") { reason = $0; sub(/^\[bot\] FAIL: /, "", reason) } }
  /^\[bot\] exit [0-9]+/ { botExit = $3 + 0 }
  END {
    fail = "none"
    if (m["timeout"] == 1) fail = "timeout"
    else if (m["signal"] != 0) fail = "crash"
    else if (m["exit"] != 0 || botExit > 0 || reason != "") fail = "bot_fail"
    else if (botExit < 0 || kills < target) fail = "short"
    wall = m["wall"] + 0; cpu = m["cpu"] + 0
    ok = (fail == "none") ? 1 : 0
    extra = ""
    if (fail == "bot_fail" && reason != "") { gsub(/"/, "", reason); extra = " reason=\"" reason "\"" }
    printf "[kills] speed=%s run=%s seed=%s target=%s kills=%d ok=%d wall=%.1fs cpu=%.1fs cpu%%=%.1f rss=%.1fMB fail=%s%s\n",
      speed, run, seed, target, kills, ok, wall, cpu, (wall > 0 ? 100 * cpu / wall : 0), m["maxrss_kb"] / 1024, fail, extra
  }' "$LOG"
