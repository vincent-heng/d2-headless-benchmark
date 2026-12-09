# d2-headless-benchmark

Density and soak benchmark for a headless Diablo II 1.14d server built on [Redivivus](https://github.com/jaenster/redivivus) (pinned at commit [950fbe79b8ee](https://github.com/jaenster/redivivus/tree/950fbe79b8ee10aa04290e4350037ca3a936b389), MIT, git submodule). Companion of [d2-headless-bot-api](https://github.com/vincent-heng/d2-headless-bot-api), which uses the same engine to run bots.

`bench` hosts N games in one server process. Each game has one character that joins, walks a few cells and leaves, in a loop, optionally at a faster-than-real-time engine frame rate. At the end it prints one `[bench]` line with CPU, memory, frame rate and run counts. `run_bench.sh` starts several processes in parallel and `density.sh` sums them up, to find how many games one machine can host. See [`docs/METHODOLOGY.md`](docs/METHODOLOGY.md) for what is measured and sample results.

A second scenario, **kills**, measures a realistic load: the example bot of [d2-headless-bot-api](https://github.com/vincent-heng/d2-headless-bot-api) kills N monsters (20 by default) in one game, at x1, x10 or x18 speed, and the run reports kills achieved, wall time, CPU time and peak memory, with failures counted. It reuses the same Redivivus build. See [Kills scenario](#kills-scenario).

## Legal notice

- **Bring your own game.** This repository contains no Blizzard files and no data extracted from them. You need your own legitimate copy of Diablo II and Lord of Destruction, patched to 1.14d.
- **Redivivus is a decompilation.** Redivivus describes itself as the shipped `Game.exe` recovered as C++ source. Its MIT license is a grant from the Redivivus authors; it cannot grant any right in Blizzard's own code. This repository only references Redivivus as a git submodule and contains none of its code.
- **Do not distribute built binaries.** Programs built from this repository link that decompilation. Build them yourself, for your own use.
- **Offline research only.** The server runs on your own machine, with your own characters. Never use this project on Battle.net, or on any server or service whose terms forbid automation.

Diablo II and Lord of Destruction are trademarks of Blizzard Entertainment. This project is not affiliated with or endorsed by Blizzard. Third-party components are listed in [`NOTICE.md`](NOTICE.md). This notice is not legal advice.

## Build

Linux or WSL Ubuntu. Tested with Ubuntu on WSL 2, clang 21.1.8, CMake 4.2.3 and Ninja 1.13.2. Python is not needed.

```sh
sudo apt install clang lld cmake ninja-build git
git clone --recursive https://github.com/vincent-heng/d2-headless-benchmark.git && cd d2-headless-benchmark
scripts/build_redivivus.sh     # the pinned engine, out of tree in build/redivivus (2 to 6 minutes)
scripts/build.sh               # build/bench
scripts/test.sh                # unit tests, no engine and no game files
scripts/build_kills.sh         # optional, for the kills scenario: build/measure and the example bot of d2-headless-bot-api
```

If you also build d2-headless-bot-api, both repositories pin the same Redivivus commit and can share one build: set `REDIVIVUS_SRC` (a checkout of the pinned commit) and `REDIVIVUS_BUILD` (its build folder) for both. The same variables let you build from any copy of the pinned commit if the upstream repository is unavailable.

## Run

Set `D2_MPQ_DIR` to your own Diablo II and Lord of Destruction 1.14d folder (the folder with `d2data.mpq`, `d2exp.mpq` and the others).

```sh
export D2_MPQ_DIR=/path/to/your/d2-1.14d
scripts/run_bench.sh 2 4 30                            # 2 processes x 4 games, 30 seconds
scripts/run_bench.sh 1 1 15 BENCH_FPS=1000 BENCH_PUMP=1 # 1 game at up to 1000 frames/s
scripts/density.sh 30 "1 4" "2 4" "4 4"                # one summary line per configuration
```

`run_bench.sh` gives process *i* the port `BENCH_BASE_PORT + i` (base 4100 by default), passes any extra `VAR=value` arguments to every process, and also saves the `[bench]` lines to the file named by `BENCH_LINES` when it is set.

### Settings of `bench`

| Variable | Default | Meaning |
| :-- | :-- | :-- |
| `D2_MPQ_DIR` | required | Your own 1.14d game folder |
| `BENCH_D2S` | required (`run_bench.sh`: `saves/Barbarian.d2s`) | Character save; each game gets a renamed copy |
| `BENCH_N` | 1 | Games in this process, 1 to 7 (the server's game limit) |
| `BENCH_SECONDS` | 20 | No new run starts after this many seconds; running runs get 8 more seconds |
| `BENCH_PORT` | 4123 | Server port |
| `BENCH_FPS` | 0 | Engine frame rate, 1 to 1000; 0 keeps the engine's 25 |
| `BENCH_PUMP` | 0 | 1 adds server passes inside each tick, as the bot API's `bot_pump_pass` does, so that frame rates above 25 are reached |

Invalid values stop `bench` with a message and exit code 2. The configuration it used is printed first as a `[config]` line.

### The `[bench]` line

| Field | Meaning |
| :-- | :-- |
| `n`, `rr` | Games in the process, and the server's return code (0 is success) |
| `wall` | Wall time of the server run, seconds |
| `passes/s` | Server main-loop passes (ticks) per second |
| `frames/s/game` | Engine frames per second, summed over the games and divided by their sampled time (about one sample a second per game) |
| `cpu` | Process CPU time (user and system) over wall time; can exceed 100% |
| `rss`, `peak` | Resident memory at exit (`VmRSS`) and its peak (`ru_maxrss`), MB |
| `runs_ok`, `avg_run` | Runs that reached their target, and their mean duration from game creation to arrival |
| `bad` | Sum of the failures below |
| `connect_err`, `send_err`, `delivery_err` | Client socket connect or send failures; save deliveries refused by the server |
| `move_timeout` | Runs whose character did not reach its target within 8 s |
| `stuck` | Runs that had not finished after 30 s |

The exit code is 0 only when every run succeeded (`bad=0`, at least one run, `rr=0`). A single slow run under heavy load therefore fails the process; that is intended for a soak test.

## Kills scenario

`bench` joins, walks and leaves. The kills scenario adds a realistic load: a character that plays. It runs the example bot of [d2-headless-bot-api](https://github.com/vincent-heng/d2-headless-bot-api) (its `BOT_STAGE=R`, one game), which walks from the Rogue Encampment to Blood Moor, explores it and kills monsters, until `KILLS` monsters are dead. A small wrapper, `build/measure`, runs the bot and reads its wall time, CPU time and peak memory from the kernel. The existing `bench` scenario is unchanged.

The bot API is fetched at a pinned commit (the head of its `main` branch when this scenario was added: [`754f7f1`](https://github.com/vincent-heng/d2-headless-bot-api/commit/754f7f1483208248ee014fdadbdcb33663ff06c2), with the modder API and the runs scenario) into `build/bot-api`, without its own submodules, and built against this repository's Redivivus build. Both repositories pin the same Redivivus commit.

```sh
scripts/build_redivivus.sh     # once, as above
scripts/build_kills.sh         # build/measure and build/bot-api/build/simple_bot (about 15 seconds)
export D2_MPQ_DIR=/path/to/your/d2-1.14d
scripts/run_kills.sh x10                       # 20 kills at x10, one run
scripts/run_kills.sh x1,x10,x18 3              # three runs at each of three speeds
KILLS=50 scripts/run_kills.sh x18 5 BOT_PUMP_MS=12   # 50 kills, five runs; extra VAR=value go to the bot
```

`run_kills.sh <speeds> [repeats] [VAR=value ...]` runs one process at a time, on port `BENCH_BASE_PORT + 1` (4101 by default). Run *r* of every speed uses the map seed `KILLS_SEED + r - 1`, so speeds are compared on the same maps. Monsters in a game do not respawn, so the kills must come from one Blood Moor; 100 is the bot's own limit.

### Speeds

| Speed | Bot settings | Meaning |
| :-- | :-- | :-- |
| `x1` | none | Real time (25 frames/s) |
| `x4` | `BOT_FPS=100 BOT_PUMP_MS=25` | About 4 times real time |
| `x10` | `BOT_FPS=250 BOT_PUMP_MS=25` | About 10 times real time |
| `x18` | `BOT_FPS=500 BOT_PUMP_MS=25` | About 18 times real time (3 runs out of 3 in the sample below) |
| `x30` | `BOT_FPS=1000 BOT_PUMP_MS=25` | About 30 times real time (1 ms frames, the engine's limit); not in the sample; at this limit a run may stall |

The names are the approximate game speed, `game seconds / wall seconds` once the character is in the game. The whole run adds about 3 seconds of server start and join, so a short run is slower than its name. How the speed-up works: [`docs/SPEED.md`](https://github.com/vincent-heng/d2-headless-bot-api/blob/main/docs/SPEED.md) of the bot API. Any `BOT_FPS` and `BOT_PUMP_MS` can be given as extra arguments, which replace the preset's.

### Settings of `run_kills.sh`

| Variable | Default | Meaning |
| :-- | :-- | :-- |
| `D2_MPQ_DIR` | required | Your own 1.14d game folder |
| `KILLS` | 20 | Monsters to kill in the game, 1 to 100 |
| `KILLS_SEED` | 12345 | Map seed of the first run of each speed |
| `KILLS_TIMEOUT` | 600 | Seconds per run before it is stopped and counted as a failure |
| `BENCH_D2S` | `saves/Barbarian.d2s` | Character save |
| `BENCH_BASE_PORT` | 4100 | The bot listens on this port plus 1 |
| `KILLS_LINES` | unset | Also save the result lines to this file |
| `KILLS_LOGS` | unset | Keep each run's bot output in this folder |
| `BOT_API_SRC` | `build/bot-api` | Use your own bot API checkout instead of the pinned one (not checked against the pin) |

### The `[kills]` and `[kills-summary]` lines

One `[kills]` line per run:

```text
[kills] speed=x10 run=1 seed=12345 target=20 kills=20 ok=1 wall=11.0s cpu=0.8s cpu%=7.6 rss=19.1MB fail=none
```

| Field | Meaning |
| :-- | :-- |
| `speed`, `run`, `seed` | Preset, run number and map seed |
| `target`, `kills` | Kills asked (`KILLS`) and kills achieved; after a failure, the kills made before it |
| `ok` | 1 when the process exited 0 and `kills` reached `target` |
| `wall` | Wall time of the whole process: server start, join, the walk to Blood Moor, the kills and leaving |
| `cpu`, `cpu%` | User plus system CPU time of the process, and over wall time (100% is one core) |
| `rss` | Peak resident memory (`ru_maxrss`), MB |
| `fail` | `none`, or the first cause that applies: `timeout` (stopped after `KILLS_TIMEOUT`), `crash` (ended by a signal), `bot_fail` (non-zero exit or a `[bot] FAIL` line, whose text follows as `reason="..."`), `short` (exit 0 but fewer kills than asked), `no_report` (the wrapper left no report) |

Then one `[kills-summary]` line per speed: runs, successes, failures by cause, kills achieved over kills asked, kills per second over the successful runs, and `wall`, `cpu` and `cpu%` as mean (minimum to maximum) over the successful runs. `rss_peak` is the largest peak over all runs. The exit code is 0 only when every run reached its kills.

Runs are not deterministic: the same seed gives the same map, but fights differ from one run to the next, so repeat each speed several times. Sample figures and the machine are in [`docs/METHODOLOGY.md`](docs/METHODOLOGY.md#kills-scenario).

## Network

While it runs, each `bench` process listens on its port **on every network interface** (the Redivivus listener cannot be bound to loopback only), and accepts joins that carry its fixed join hash. Run it on a trusted machine or block the ports (`4101` and up with `run_bench.sh`) in your firewall. See [`SECURITY.md`](SECURITY.md).

## Why a separate repository

The `bench` scenario measures the server, not a bot: it needs no bot API, no recorder and no viewer, and its results depend on the machine rather than on bot logic. Only the [kills scenario](#kills-scenario) runs the bot API (the example bot, fetched at a pinned commit). The two repositories share the Redivivus pin, the build approach and two small engine reads with d2-headless-bot-api (`src/engine_reads.cpp` mirrors two bot API functions and its pump pass). When the pin moves, update both repositories together.

MIT (see [`LICENSE`](LICENSE)).
