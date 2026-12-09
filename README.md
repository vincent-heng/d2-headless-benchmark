# d2-server-bench

Density and soak benchmark for a headless Diablo II 1.14d server built on [Redivivus](https://github.com/jaenster/redivivus) (pinned at commit 950fbe79b8ee, MIT, git submodule). Companion of d2-headless-bot-api.

`bench` runs N games in one server process (one character each, joining and walking in loops, optionally at a faster-than-real-time engine frame rate) and prints one `[bench]` line per process: cpu, rss, frames/s per game, passes/s, runs ok/bad.

## You need your own game files
No Blizzard files are included. Set `D2_MPQ_DIR` to your own Diablo II + LoD 1.14d folder.

## Build and run (Linux / WSL Ubuntu)
```sh
sudo apt install clang lld cmake ninja-build git
git clone --recursive <this repo> && cd d2-server-bench
scripts/build_redivivus.sh && scripts/build.sh
export D2_MPQ_DIR=/path/to/your/d2-1.14d
scripts/run_bench.sh 2 4 30                 # 2 processes x 4 games, 30 seconds
scripts/density.sh 30 "1 4" "2 4" "4 4"     # one summary line per configuration
```
Env of `bench`: `RD_N` (games per process, max 7), `RD_SECONDS`, `RD_PORT`, `RD_FPS` (engine frame rate, default 25), `RD_PUMP=1` (extra frame passes inside on_tick), `RD_D2S` (save, default `saves/Barbarian.d2s`).

Results depend on the machine; record your CPU, core count and commit with any figures you publish. MIT (see LICENSE); third-party notices in NOTICE.md.
