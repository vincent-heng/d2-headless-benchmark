# Methodology

What `bench` measures, how, and what the figures looked like on one machine.

## One run

Each game slot in a `bench` process loops over runs. One run is:

1. **Create**: the server creates a game (`rd_game_create`), and the client delivers its renamed copy of the save.
2. **Join**: a TCP client on the loopback interface connects to the server's port, logs on (packet `0x68`), waits 25 ticks for the game to load, then enters (packet `0x6b`).
3. **Walk**: once the character is in the game, the client reads its position from the engine and sends one move (packet `0x03`) to a cell 6 to the east and 2 to the south.
4. **Arrive**: the run succeeds when the character is within 3 cells of the target and has moved. It fails as `move_timeout` if that takes more than 8 seconds.
5. **Leave**: the client quits (packet `0x69`), the game is closed, and the slot starts the next run.

A run that has not finished after 30 seconds is counted as `stuck` and the slot is reset. No new run starts after `BENCH_SECONDS`; runs in progress then get 8 more seconds.

The client is a state machine stepped from the server's own tick callback (`on_tick`), so the clients cost almost nothing next to the server. The waits in steps 2 and 5 count ticks, not frames: they keep the protocol order safe, and they make a run last about 1.2 seconds at the engine's normal 25 frames per second. A run therefore measures that the server stays responsive, not how fast a game can be played.

## What is measured

- **Frame rate per game.** About once a second, each running game's frame counter is read from the engine (`bench_game_frame`). The frames gained, summed over the games, divided by the time between samples, gives `frames/s/game`. At 25 frames/s, a value below 25 means the server cannot keep up.
- **Server passes.** `passes/s` counts calls of the tick callback, that is, passes of the server's main loop.
- **Cost.** `cpu` is the process's user and system CPU time over wall time. `rss` is `VmRSS` at the end and `peak` is `ru_maxrss`.
- **Correctness.** `runs_ok` and the failure counters. A configuration that loses runs is overloaded or broken, whatever its frame rate.

`density.sh` runs `run_bench.sh` once per configuration and averages `frames/s/game`, `passes/s` and `avg_run` over the processes without weighting (each process has the same number of games), and sums CPU, memory and run counts.

## Faster than real time

`BENCH_FPS=1000` asks the engine for up to 1000 frames per second. The server's main loop alone does not get there, so `BENCH_PUMP=1` adds server passes inside each tick for 25 ms of wall time. Each extra pass is the same as the bot API's `bot_pump_pass`: handle incoming packets, process all games once, dispatch outgoing packets. With the pump, `frames/s/game` shows how fast games advance. Runs do not get shorter, because their waits count ticks and the pump makes ticks longer.

## Repetitions and warm-up

There is no separate warm-up: the first runs include loading the game data, which takes well under a second against a 20 to 30 second measurement. The sample results below come from one 30 second measurement per configuration. Repeat each configuration a few times before you compare figures, and record the machine with them: CPU, core count, memory, OS, compiler, and the commits of this repository and of Redivivus.

## Sample results

Machine: AMD Ryzen 7 5800H (8 cores, 16 threads), 8 GB of memory given to WSL 2, Ubuntu on WSL 2 (kernel 6.18), clang 21.1.8. Redivivus 950fbe79b8ee, this repository at the commit that added this file. One 30 second measurement each, `saves/Barbarian.d2s`, 7 games per process except the first row.

### Real time (25 frames/s)

`scripts/density.sh 30 "1 1" "1 7" "4 7" "8 7" "16 7" "32 7"`

| Processes x games | Games | frames/s/game | passes/s | CPU (sum) | RSS (sum) | Runs OK | Failures | Mean run |
| :-- | --: | --: | --: | --: | --: | --: | --: | --: |
| 1 x 1 | 1 | 25.1 | 44.7 | 2% | 12 MB | 23 | 0 | 1.17 s |
| 1 x 7 | 7 | 24.9 | 29.0 | 4% | 13 MB | 107 | 0 | 1.23 s |
| 4 x 7 | 28 | 24.9 | 28.5 | 16% | 52 MB | 425 | 0 | 1.23 s |
| 8 x 7 | 56 | 24.8 | 28.3 | 33% | 104 MB | 840 | 0 | 1.24 s |
| 16 x 7 | 112 | 24.7 | 27.9 | 73% | 208 MB | 1680 | 0 | 1.25 s |
| 32 x 7 | 224 | 24.6 | 27.3 | 148% | 416 MB | 3360 | 0 | 1.26 s |

CPU is in percent of one core: 224 games used about 1.5 of the 16 hardware threads, at about 13 MB per process. These games are nearly empty (one character, in town, walking a few cells), so they are a lower bound on the cost of a real game, not an estimate of it.

### Faster than real time (`BENCH_FPS=1000 BENCH_PUMP=1`)

`scripts/run_bench.sh <processes> <games> 30 BENCH_FPS=1000 BENCH_PUMP=1`

| Processes x games | Games | frames/s/game (per process) | CPU per process | Runs OK | Failures |
| :-- | --: | :-- | --: | --: | --: |
| 1 x 1 | 1 | 1000.0 | 3.7% | 12 | 0 |
| 1 x 7 | 7 | 870.5 | 7.8% | 70 | 0 |
| 4 x 7 | 28 | 852.7 to 866.8 | 7.6 to 8.0% | 280 | 0 |
| 8 x 7 | 56 | 852.0 to 865.7 | 7.8 to 8.2% | 560 | 0 |

One game reaches the 1000 frames/s cap. Seven games in one process share the pump passes and reach about 860 frames/s each, about 35 times real time. The CPU figures stay low because the pump sleeps 0.3 ms between passes; it is limited by those passes, not by the CPU. More processes did not slow each other down at this size.

## Kills scenario

`scripts/run_kills.sh` measures a bot that plays instead of a character that walks. What runs, and the settings, are in the README ([Kills scenario](../README.md#kills-scenario)); this section says what the figures mean.

- **The task.** The example bot of d2-headless-bot-api (`BOT_STAGE=R`, `BOT_RUNS=1`, `BOT_KILLS=20`) hosts the server in its own process, joins with a level 1 Barbarian, walks from the Rogue Encampment to Blood Moor, explores it, fights, and leaves once 20 monsters are dead. Monsters do not respawn within a game, so the task depends on the map: the seed of each run is fixed, and the same seeds are used at every speed.
- **Wall time** is the whole process, from `exec` to exit, so it includes the server start and the join (about 3 s). At x18 that fixed part is a third of the figure.
- **CPU time and peak memory** come from the kernel's accounting for the child process (`wait4`, `ru_utime`, `ru_stime`, `ru_maxrss`), read by `build/measure`. No sampling is involved.
- **Failures** are counted by cause (`timeout`, `crash`, `bot_fail`, `short`, `no_report`) and a failed run never enters the means. A run that reaches fewer kills than asked is a failure, however fast.
- **Speed.** The presets set the bot's `BOT_FPS` and `BOT_PUMP_MS` (frame rate and pump time, see the bot API's `docs/SPEED.md`). Their names are approximate: the game time of a run varies from one run to the next (the same seed gives the same map, not the same fights), so only the means over several runs are comparable.
- **One process at a time.** These figures are the cost of one game with one playing bot. For the cost of many idle games, use `bench` and `density.sh`.

### Sample results

Machine: AMD Ryzen 7 5800H (8 cores, 16 threads), Ubuntu on WSL 2 (kernel 6.18), clang 21.1.8. Redivivus 950fbe79b8ee, bot API 754f7f1, `saves/Barbarian.d2s`, 20 kills, seeds 12345 to 12347, 2026-12-09.

`scripts/run_kills.sh x1,x10,x18 3`

| Speed | Runs OK | Wall, mean (min to max) | CPU, mean | CPU over wall | Peak RSS | Kills per second |
| :-- | :-- | :-- | --: | --: | --: | --: |
| x1 | 3 of 3 | 103.2 s (80.7 to 119.3) | 1.0 s | 1.0% | 19.3 MB | 0.19 |
| x10 | 3 of 3 | 12.8 s (9.4 to 17.0) | 0.8 s | 6.2% | 19.2 MB | 1.56 |
| x18 | 3 of 3 | 8.6 s (6.2 to 10.9) | 0.6 s | 7.4% | 19.2 MB | 2.33 |

A playing bot costs about 19 MB and 1 second of CPU per 20 kills at any speed: speeding up the game shortens the wall time and raises the share of a core it uses (1% to 7%), without changing the total work much. Three runs per speed is a small sample; repeat more before comparing machines.
