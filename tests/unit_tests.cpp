// Unit tests of the configuration parsing and the save helpers. Run: scripts/test.sh
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "bench_config.h"
#include "measure_report.h"

static int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                                  \
    do {                                                                             \
        g_checks++;                                                                  \
        if (!(cond)) {                                                               \
            g_failures++;                                                            \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                            \
    } while (0)

static std::map<std::string, std::string> g_env;
static const char* fakeEnv(const char* name) {
    auto it = g_env.find(name);
    return it == g_env.end() ? nullptr : it->second.c_str();
}

static bool parse(BenchConfig* c, std::string* err) { return parseConfig(fakeEnv, c, err); }

static void testConfig() {
    BenchConfig c;
    std::string err;
    g_env = {};
    CHECK(!parse(&c, &err) && err.find("D2_MPQ_DIR") != std::string::npos);
    g_env = {{"D2_MPQ_DIR", "/d2"}, {"BENCH_D2S", "s.d2s"}};
    CHECK(parse(&c, &err) && c.games == 1 && c.seconds == 20 && c.port == 4123 && c.fps == 0 && !c.pump);
    g_env["BENCH_N"] = "7";
    g_env["BENCH_FPS"] = "1000";
    g_env["BENCH_PUMP"] = "1";
    CHECK(parse(&c, &err) && c.games == 7 && c.fps == 1000 && c.pump);
    g_env["BENCH_N"] = "8";
    CHECK(!parse(&c, &err) && err.find("BENCH_N") != std::string::npos);
    g_env["BENCH_N"] = "0";
    CHECK(!parse(&c, &err));
    g_env["BENCH_N"] = "-1";
    CHECK(!parse(&c, &err));
    g_env["BENCH_N"] = "2";
    g_env["BENCH_SECONDS"] = "abc";
    CHECK(!parse(&c, &err) && err.find("BENCH_SECONDS") != std::string::npos);
    g_env["BENCH_SECONDS"] = "30";
    g_env["BENCH_PORT"] = "70000";
    CHECK(!parse(&c, &err));
    g_env["BENCH_PORT"] = "4101";
    CHECK(parse(&c, &err) && c.games == 2 && c.seconds == 30 && c.port == 4101);
}

static std::vector<uint8_t> fakeSave() {
    std::vector<uint8_t> s(64, 0);
    const uint32_t magic = 0xaa55aa55u;
    memcpy(s.data(), &magic, 4);
    for (size_t i = 0x30; i < s.size(); i++) s[i] = (uint8_t)i;
    return s;
}

static void testSave() {
    std::vector<uint8_t> s = fakeSave();
    CHECK(isSave(s));
    CHECK(!isSave(std::vector<uint8_t>(s.begin(), s.begin() + 16)));
    std::vector<uint8_t> bad = s;
    bad[0] = 0;
    CHECK(!isSave(bad));
    // The checksum ignores its own field.
    std::vector<uint8_t> t = s;
    t[0x0c] = 0x12;
    CHECK(saveChecksum(t) == saveChecksum(s));
    t[0x3f] ^= 1;
    CHECK(saveChecksum(t) != saveChecksum(s));
    // Known value: rotate-left-and-add over a tiny buffer.
    std::vector<uint8_t> tiny = {1, 2, 3};
    CHECK(saveChecksum(tiny) == ((((1u << 1) + 2) << 1) + 3));
    std::vector<uint8_t> r = renamedSave(s, "Botab");
    CHECK(memcmp(r.data() + 0x14, "Botab\0", 6) == 0);
    uint32_t stored;
    memcpy(&stored, r.data() + 0x0c, 4);
    CHECK(stored == saveChecksum(r));
}

static void testNames() {
    CHECK(clientName(0, 4101) != clientName(0, 4102));
    CHECK(clientName(0, 4101) != clientName(1, 4101));
    for (int port : {1, 80, 4099, 4123, 65535}) {
        const std::string n = clientName(6, port);
        bool letters = true;
        for (char ch : n) letters = letters && ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'));
        CHECK(letters && n.size() == 5);
    }
}

static void testMeasureReport() {
    MeasureResult r;
    r.wall = 12.3456;
    r.user = 1.2;
    r.sys = 0.3;
    r.maxRssKb = 19456;
    CHECK(formatReport(r) == "wall=12.346 user=1.200 sys=0.300 cpu=1.500 maxrss_kb=19456 exit=0 signal=0 timeout=0");
    CHECK(measureExitCode(r) == 0);
    r.exitCode = 3;
    CHECK(measureExitCode(r) == 3 && formatReport(r).find("exit=3 signal=0") != std::string::npos);
    r.exitCode = 0;
    r.signal = 9;
    CHECK(measureExitCode(r) == 137 && formatReport(r).find("signal=9") != std::string::npos);
    r.timedOut = true;  // the time limit wins over the signal that enforced it
    CHECK(measureExitCode(r) == 124 && formatReport(r).find("timeout=1") != std::string::npos);
}

int main() {
    testConfig();
    testSave();
    testNames();
    testMeasureReport();
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
