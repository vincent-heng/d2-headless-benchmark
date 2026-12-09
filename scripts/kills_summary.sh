#!/bin/bash
# usage: kills_summary.sh < [kills] lines     (run_kills.sh calls this; tests/kills_test.sh feeds it fixtures)
# One [kills-summary] line per speed, in order of first appearance:
#   runs, ok and the failures by kind; kills achieved over kills asked; kills/s over the successful runs;
#   wall, cpu and cpu% as mean (min to max) over the successful runs; rss as the largest peak over all runs.
set -euo pipefail
awk '
  function val(tok,   a) { split(tok, a, "="); v = a[2]; gsub(/[sMB%]/, "", v); return v + 0 }
  /^\[kills\] / {
    sp = ""; ok = 0
    for (i = 2; i <= NF; i++) {
      split($i, a, "=")
      if (a[1] == "speed") sp = a[2]
      else if (a[1] == "ok") ok = a[2] + 0
      else if (a[1] == "target") tg = a[2] + 0
      else if (a[1] == "kills") ki = a[2] + 0
      else if (a[1] == "wall") w = val($i)
      else if (a[1] == "cpu") c = val($i)
      else if (a[1] == "rss") r = val($i)
      else if (a[1] == "fail") f = a[2]
    }
    if (!(sp in seen)) { seen[sp] = 1; order[++ns] = sp }
    runs[sp]++; ask[sp] += tg; got[sp] += ki
    if (r > rss[sp]) rss[sp] = r
    if (ok) {
      oks[sp]++; sw[sp] += w; sc[sp] += c
      if (oks[sp] == 1 || w < wmin[sp]) wmin[sp] = w
      if (oks[sp] == 1 || w > wmax[sp]) wmax[sp] = w
      if (oks[sp] == 1 || c < cmin[sp]) cmin[sp] = c
      if (oks[sp] == 1 || c > cmax[sp]) cmax[sp] = c
      sk[sp] += ki
    } else fails[sp, f]++
  }
  END {
    for (j = 1; j <= ns; j++) {
      s = order[j]; o = oks[s] + 0
      printf "[kills-summary] speed=%s runs=%d ok=%d failed=%d (timeout=%d crash=%d bot_fail=%d short=%d no_report=%d) kills=%d/%d",
        s, runs[s], o, runs[s] - o, fails[s, "timeout"], fails[s, "crash"], fails[s, "bot_fail"], fails[s, "short"], fails[s, "no_report"], got[s], ask[s]
      if (o > 0)
        printf " kills/s=%.2f wall=%.1fs (%.1f to %.1f) cpu=%.1fs (%.1f to %.1f) cpu%%=%.1f", sk[s] / sw[s], sw[s] / o, wmin[s], wmax[s],
          sc[s] / o, cmin[s], cmax[s], 100 * sc[s] / sw[s]
      printf " rss_peak=%.1fMB\n", rss[s]
    }
  }'
