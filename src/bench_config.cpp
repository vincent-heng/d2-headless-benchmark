#include "bench_config.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace {
const uint32_t kSaveMagic = 0xaa55aa55u;
const size_t kNameOffset = 0x14, kChecksumOffset = 0x0c, kHeaderSize = 0x30;

// Parses an optional integer variable within [lo, hi]. Missing or empty keeps *out.
bool readInt(const char* (*get)(const char*), const char* name, long lo, long hi, long* out, std::string* error) {
    const char* s = get(name);
    if (!s || !*s) return true;
    errno = 0;
    char* end = nullptr;
    const long v = strtol(s, &end, 10);
    if (errno || *end || v < lo || v > hi) {
        *error = std::string(name) + " must be an integer from " + std::to_string(lo) + " to " + std::to_string(hi) + ", got \"" + s + "\"";
        return false;
    }
    *out = v;
    return true;
}
}  // namespace

bool parseConfig(const char* (*get)(const char*), BenchConfig* out, std::string* error) {
    BenchConfig c;
    const char* dir = get("D2_MPQ_DIR");
    const char* save = get("BENCH_D2S");
    if (!dir || !*dir) { *error = "set D2_MPQ_DIR to your own Diablo II 1.14d folder"; return false; }
    if (!save || !*save) { *error = "set BENCH_D2S to a .d2s save"; return false; }
    c.mpqDir = dir;
    c.save = save;
    long games = c.games, seconds = c.seconds, port = c.port, fps = c.fps, pump = 0;
    if (!readInt(get, "BENCH_N", 1, kMaxGames, &games, error) || !readInt(get, "BENCH_SECONDS", 1, 86400, &seconds, error) ||
        !readInt(get, "BENCH_PORT", 1, 65535, &port, error) || !readInt(get, "BENCH_FPS", 0, 1000, &fps, error) ||
        !readInt(get, "BENCH_PUMP", 0, 1, &pump, error))
        return false;
    c.games = (int)games;
    c.seconds = seconds;
    c.port = (int)port;
    c.fps = (int)fps;
    c.pump = pump != 0;
    *out = c;
    return true;
}

bool isSave(const std::vector<uint8_t>& save) {
    return save.size() >= kHeaderSize && memcmp(save.data(), &kSaveMagic, 4) == 0;
}

uint32_t saveChecksum(const std::vector<uint8_t>& save) {
    uint32_t sum = 0;
    for (size_t i = 0; i < save.size(); i++) {
        const uint8_t byte = (i >= kChecksumOffset && i < kChecksumOffset + 4) ? 0 : save[i];
        sum = ((sum << 1) | (sum >> 31)) + byte;
    }
    return sum;
}

std::vector<uint8_t> renamedSave(const std::vector<uint8_t>& save, const std::string& name) {
    std::vector<uint8_t> s = save;
    memset(s.data() + kNameOffset, 0, 16);
    memcpy(s.data() + kNameOffset, name.data(), name.size() < 15 ? name.size() : 15);
    const uint32_t sum = saveChecksum(s);
    memcpy(s.data() + kChecksumOffset, &sum, 4);
    return s;
}

std::string clientName(int index, int port) {
    std::string n = "Bot";
    n += (char)('a' + index % 26);
    n += (char)('a' + port % 26);
    return n;
}
