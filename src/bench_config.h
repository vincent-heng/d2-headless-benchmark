// Configuration and save-file helpers of the benchmark. No engine access, so they are unit tested
// (tests/unit_tests.cpp).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct BenchConfig {
    int games = 1;          // BENCH_N: games in this process, 1..kMaxGames
    long seconds = 20;      // BENCH_SECONDS: no new run starts after this many seconds
    int port = 4123;        // BENCH_PORT: server port, 1..65535
    int fps = 0;            // BENCH_FPS: engine frame rate, 0 = engine default (25)
    bool pump = false;      // BENCH_PUMP=1: extra server passes inside on_tick
    std::string mpqDir;     // D2_MPQ_DIR
    std::string save;       // BENCH_D2S
};

const int kMaxGames = 7;  // the server is created with max_games = 7

// Reads the configuration from a getenv-like function. Returns false with a message in *error when a
// value is missing, not a number, or out of range.
bool parseConfig(const char* (*get)(const char*), BenchConfig* out, std::string* error);

// Checks the .d2s header (signature 0xaa55aa55 and a size large enough for the fields used here).
bool isSave(const std::vector<uint8_t>& save);
// The .d2s checksum: rotate left by one and add each byte, with the checksum field (offset 0x0c) zeroed.
uint32_t saveChecksum(const std::vector<uint8_t>& save);
// Copy of a save with another character name (offset 0x14, 16 bytes) and a fixed checksum.
std::vector<uint8_t> renamedSave(const std::vector<uint8_t>& save, const std::string& name);
// Character name of client `index` in the process using `port`: "Bot", a letter per client, then a
// letter derived from the port so that parallel processes use distinct names. Always letters only.
std::string clientName(int index, int port);
