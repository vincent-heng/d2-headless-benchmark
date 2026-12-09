# Changelog

## Unreleased

First public version.

- `bench`: N games in one Redivivus server process, each looping create, join, walk and leave, with an optional faster-than-real-time frame rate (`BENCH_FPS`, `BENCH_PUMP`).
- Checked settings (`BENCH_*`), a `[config]` line at start, and failures counted by kind (`connect_err`, `send_err`, `delivery_err`, `move_timeout`, `stuck`).
- `run_bench.sh` (parallel processes) and `density.sh` (one summary line per configuration).
- Methodology and sample results in `docs/METHODOLOGY.md`.
- Unit tests and CI for everything that needs no game files.
