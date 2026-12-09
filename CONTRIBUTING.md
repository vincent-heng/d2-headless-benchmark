# Contributing

Issues and pull requests are welcome. Please keep the [legal notice](README.md#legal-notice) in mind: never add game files, data extracted from them, or code copied from Redivivus or from the game.

## Build and test

See the README for the build. Before sending a change:

```sh
scripts/test.sh                        # unit tests (no engine, no game files)
scripts/build.sh                       # must build without warnings
scripts/run_bench.sh 1 2 20            # with your own game files in D2_MPQ_DIR: expect bad=0
scripts/run_kills.sh x10               # with your own game files: expect ok=1, 20 kills
shellcheck scripts/*.sh tests/*.sh    # ShellCheck 0.12.0, settings in .shellcheckrc
```

CI runs the first two and shellcheck (`.github/workflows/ci.yml`). Benchmark runs need game files, so they only run on your machine; say in the pull request that one passed.

## Code layout

| Path | Contents |
| :-- | :-- |
| `src/bench.cpp` | The benchmark: server setup, the client state machine, the result line |
| `src/bench_config.cpp` | Settings parsing and save helpers, no engine access (unit tested) |
| `src/engine_reads.cpp` | The only file that includes engine headers, compiled with the engine's own flags |
| `src/measure.cpp`, `src/measure_report.cpp` | `build/measure`, the timing wrapper of the kills scenario (the report format is unit tested) |
| `scripts/` | Build, run and summary scripts (`run_kills.sh`, `build_kills.sh`, `fetch_bot_api.sh` for the kills scenario) |
| `tests/unit_tests.cpp`, `tests/kills_test.sh` | Unit tests; tests of the kills scripts on canned output |

New C and C++ code follows `.clang-format`. If you change what a `[bench]` field means, update the README table, `docs/METHODOLOGY.md` and `CHANGELOG.md` together, because published figures are compared field by field.

## Commits

Write commit messages and all committed text in English. One topic per commit; describe what changed and why.
