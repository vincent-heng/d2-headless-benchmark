# Contributing

Issues and pull requests are welcome. Please keep the [legal notice](README.md#legal-notice) in mind: never add game files, data extracted from them, or code copied from Redivivus or from the game.

## Build and test

See the README for the build. Before sending a change:

```sh
scripts/test.sh                        # unit tests (no engine, no game files)
scripts/build.sh                       # must build without warnings
scripts/run_bench.sh 1 2 20            # with your own game files in D2_MPQ_DIR: expect bad=0
shellcheck scripts/*.sh                # ShellCheck 0.12.0, settings in .shellcheckrc
```

CI runs the first two and shellcheck (`.github/workflows/ci.yml`). Benchmark runs need game files, so they only run on your machine; say in the pull request that one passed.

## Code layout

| Path | Contents |
| :-- | :-- |
| `src/bench.cpp` | The benchmark: server setup, the client state machine, the result line |
| `src/bench_config.cpp` | Settings parsing and save helpers, no engine access (unit tested) |
| `src/engine_reads.cpp` | The only file that includes engine headers, compiled with the engine's own flags |
| `scripts/` | Build, run and summary scripts |
| `tests/unit_tests.cpp` | Unit tests |

New C and C++ code follows `.clang-format`. If you change what a `[bench]` field means, update the README table, `docs/METHODOLOGY.md` and `CHANGELOG.md` together, because published figures are compared field by field.

## Commits

Write commit messages and all committed text in English. One topic per commit; describe what changed and why.
