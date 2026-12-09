# Security

Each `bench` process starts a Redivivus game server inside its own process. While it runs:

- The server listens on `BENCH_PORT` (`run_bench.sh`: 4101 and up) **on every network interface**. The Redivivus listener cannot be bound to the loopback interface only.
- Any client that sends the bench's fixed join hash and the character name of a run can join that game.

Run it on a trusted machine, or block the ports in your firewall. Do not expose them to the internet.

To report a security problem in this repository's own code, open a GitHub issue without exploit details and ask for a private contact, or use GitHub's private vulnerability reporting if it is enabled. Problems in the engine itself belong to [Redivivus](https://github.com/jaenster/redivivus).
