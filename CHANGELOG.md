# Changelog

## Unreleased

First public version.

- `bench`: N games in one Redivivus server process, each looping create, join, walk and leave, with an optional faster-than-real-time frame rate (`BENCH_FPS`, `BENCH_PUMP`).
- Checked settings (`BENCH_*`), a `[config]` line at start, and failures counted by kind (`connect_err`, `send_err`, `delivery_err`, `move_timeout`, `stuck`).
- `run_bench.sh` (parallel processes) and `density.sh` (one summary line per configuration).
- Methodology and sample results in `docs/METHODOLOGY.md`.
- Unit tests and CI for everything that needs no game files.
- Kills scenario: `scripts/run_kills.sh <speeds> [repeats]` runs the example bot of d2-headless-bot-api (pinned at 754f7f1, fetched by `scripts/fetch_bot_api.sh`, built by `scripts/build_kills.sh`) to kill `KILLS` monsters (default 20) at x1, x4, x10, x18 or x30, and prints per run the kills achieved, wall time, CPU time and peak memory, with failures counted by cause, and a summary per speed. `build/measure` takes the figures from the kernel's accounting of the child process. The `bench` scenario is unchanged.
- Tests for the kills scenario that need no game files (`tests/kills_test.sh`, run by `scripts/test.sh`).
