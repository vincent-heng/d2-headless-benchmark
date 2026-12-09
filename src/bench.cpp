// Density and speed benchmark: N games in one server process, one character each, joining, walking a
// few cells and leaving, in a loop. Optionally faster than real time. Methodology: docs/METHODOLOGY.md.
// Environment: D2_MPQ_DIR, BENCH_D2S, BENCH_N, BENCH_SECONDS, BENCH_PORT, BENCH_FPS, BENCH_PUMP (see
// bench_config.h and the README). Prints one "[bench]" line; exit code 0 only if every run succeeded.
#include <redivivus/server.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bench_config.h"
#include "engine_reads.h"

namespace {

const uint32_t kJoinHash = 0x5eed1234u;  // any value: validateJoin only compares it with itself
const long kRunTimeoutMs = 30000;        // a run that has not finished after 30 s is stuck
const long kMoveTimeoutMs = 8000;        // the character must reach its target within 8 s
const long kShutdownGraceMs = 8000;      // after the deadline, running runs get this long to finish

long nowMs() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

enum State { CREATE, CONNECT, LOGON, WAIT_LOAD, WAIT_PLAYER, WAIT_MOVE, LEAVE };

// Failure counters, one per cause, so that overload can be told apart from a bug.
struct Failures {
    long connect = 0, send = 0, delivery = 0, moveTimeout = 0, stuck = 0;
    long total() const { return connect + send + delivery + moveTimeout + stuck; }
    void add(const Failures& o) {
        connect += o.connect; send += o.send; delivery += o.delivery; moveTimeout += o.moveTimeout; stuck += o.stuck;
    }
};

struct Client {
    int idx = 0, stateTicks = 0, sock = -1, runs = 0, ok = 0;
    State state = CREATE;
    Failures failed;
    std::string name, account;
    char game[16] = {};
    std::vector<uint8_t> save;
    rd_game_id gid = 0;
    bool entered = false, left = false, loadPending = false;
    rd_request_id req = 0;
    int x0 = 0, y0 = 0, tx = 0, ty = 0, x = 0, y = 0;
    long moveMs = 0, runStartMs = 0, sumRunMs = 0, lastSampleMs = 0;
    int lastFrame = -1;
    long frames = 0, frameMs = 0;  // engine frames seen and the time they took, for frames/s/game
};

BenchConfig gCfg;
std::vector<Client> gClients;
rd_server* gServer = nullptr;
long gStart = 0, gTicks = 0, gDeadline = 0;

Client* byName(const char* n) {
    for (auto& c : gClients)
        if (c.name == n) return &c;
    return nullptr;
}

int32_t RD_CALL validateJoin(void*, const rd_join_request* r, rd_join_grant* g) {
    Client* c = byName(r->char_name);
    if (!c || r->game_id != c->gid || r->game_hash != kJoinHash) return 0;
    snprintf(g->account_name, sizeof g->account_name, "%s", c->account.c_str());
    return 1;
}
void RD_CALL loadCharacter(void*, const rd_character_request* r) {
    if (Client* c = byName(r->char_name)) {
        c->req = r->request_id;
        c->loadPending = true;
    }
}
void RD_CALL saveCharacter(void*, const rd_character_save*) {}
void RD_CALL onEnter(void*, const rd_player_info* p) {
    if (Client* c = byName(p->char_name)) c->entered = true;
}
void RD_CALL onLeave(void*, const rd_player_info* p) {
    if (Client* c = byName(p->char_name)) c->left = true;
}

// The server's stream is drained and ignored: positions are read in-process.
void drain(Client& c) {
    uint8_t b[4096];
    while (recv(c.sock, b, sizeof b, 0) > 0) {}
}
void sendPacket(Client& c, const uint8_t* p, size_t n) {
    if (send(c.sock, p, n, 0) != (ssize_t)n) c.failed.send++;
}
void setState(Client& c, State s) {
    c.state = s;
    c.stateTicks = 0;
}
void resetRun(Client& c) {
    if (c.sock >= 0) {
        close(c.sock);
        c.sock = -1;
    }
    c.entered = c.left = c.loadPending = false;
    c.lastFrame = -1;
    c.runs++;
    setState(c, CREATE);
}

// One run: create a game, connect, log on (0x68), enter (0x6b), run 6 cells east and 2 south (0x03),
// leave (0x69).
void step(Client& c) {
    c.stateTicks++;
    if (c.sock >= 0) drain(c);
    if (c.loadPending) {
        c.loadPending = false;
        if (rd_character_deliver(gServer, c.req, c.save.data(), (uint32_t)c.save.size()) != RD_OK) c.failed.delivery++;
    }
    const long now = nowMs();
    if (c.state != CREATE && now - c.runStartMs > kRunTimeoutMs) {
        c.failed.stuck++;
        rd_game_close(gServer, c.gid);
        resetRun(c);
        return;
    }
    switch (c.state) {
    case CREATE: {
        if (now >= gDeadline) return;  // no new run after the deadline
        rd_game_params p = {};
        snprintf(c.game, sizeof c.game, "g%d_%d", c.idx, c.runs);
        p.name = c.game;
        p.expansion = 1;
        if (rd_game_create(gServer, &p, &c.gid) != RD_OK) return;  // no free slot yet: retry on a later pass
        c.runStartMs = now;
        setState(c, CONNECT);
        break;
    }
    case CONNECT: {
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_port = htons((uint16_t)gCfg.port);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        c.sock = socket(AF_INET, SOCK_STREAM, 0);
        if (c.sock < 0 || connect(c.sock, (sockaddr*)&a, sizeof a) != 0) {
            if (c.sock >= 0) close(c.sock);
            c.sock = -1;
            c.failed.connect++;
            return;
        }
        int one = 1;
        setsockopt(c.sock, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
        fcntl(c.sock, F_SETFL, fcntl(c.sock, F_GETFL) | O_NONBLOCK);
        setState(c, LOGON);
        break;
    }
    case LOGON:
        if (c.stateTicks >= 5) {
            uint8_t a[37] = {0x68};
            memcpy(a + 1, &kJoinHash, 4);
            a[5] = (uint8_t)c.gid;
            a[6] = (uint8_t)(c.gid >> 8);
            a[7] = c.save[0x28];  // character class
            a[8] = 0x0e;          // version
            memcpy(a + 0x15, c.name.data(), c.name.size());
            sendPacket(c, a, sizeof a);
            setState(c, WAIT_LOAD);
        }
        break;
    case WAIT_LOAD:
        if (c.stateTicks >= 25) {
            const uint8_t enter = 0x6b;
            sendPacket(c, &enter, 1);
            setState(c, WAIT_PLAYER);
        }
        break;
    case WAIT_PLAYER:
        if (c.entered && c.stateTicks > 10) {
            int ex, ey;
            if (!bench_player_pos(c.game, c.name.c_str(), &ex, &ey)) break;
            c.x0 = c.x = ex;
            c.y0 = c.y = ey;
            c.tx = ex + 6;
            c.ty = ey + 2;
            const uint8_t m[5] = {0x03, (uint8_t)c.tx, (uint8_t)(c.tx >> 8), (uint8_t)c.ty, (uint8_t)(c.ty >> 8)};
            sendPacket(c, m, sizeof m);
            c.moveMs = now;
            setState(c, WAIT_MOVE);
        }
        break;
    case WAIT_MOVE: {
        int ex, ey;
        if (bench_player_pos(c.game, c.name.c_str(), &ex, &ey)) {
            c.x = ex;
            c.y = ey;
        }
        const bool arrived = (c.x - c.tx) * (c.x - c.tx) + (c.y - c.ty) * (c.y - c.ty) <= 9 && (c.x != c.x0 || c.y != c.y0);
        if (arrived || now - c.moveMs > kMoveTimeoutMs) {
            if (arrived) {
                c.ok++;
                c.sumRunMs += now - c.runStartMs;
            } else {
                c.failed.moveTimeout++;
            }
            const uint8_t quit = 0x69;
            sendPacket(c, &quit, 1);
            setState(c, LEAVE);
        }
        break;
    }
    case LEAVE:
        if (c.left || c.stateTicks > 25 * 5) {
            rd_game_close(gServer, c.gid);
            resetRun(c);
        }
        break;
    }
    // Frame rate sample, about once a second per running game.
    if (c.state >= WAIT_LOAD && now - c.lastSampleMs >= 1000) {
        const int f = bench_game_frame(c.game);
        if (f >= 0 && c.lastFrame >= 0 && c.lastSampleMs) {
            c.frames += f - c.lastFrame;
            c.frameMs += now - c.lastSampleMs;
        }
        if (f >= 0) {
            c.lastFrame = f;
            c.lastSampleMs = now;
        }
    }
}

int32_t RD_CALL onTick(void*) {
    gTicks++;
    static bool fpsSet = false;
    if (!fpsSet) {
        fpsSet = true;
        if (gCfg.fps > 0) bench_set_frame_rate(gCfg.fps);
    }
    for (auto& c : gClients) step(c);
    if (gCfg.pump) {  // extra passes for 25 ms of wall time (docs/METHODOLOGY.md)
        const long t0 = nowMs();
        while (nowMs() - t0 < 25) {
            bench_pump_pass();
            usleep(300);
        }
    }
    const long now = nowMs();
    if (now > gDeadline + kShutdownGraceMs) return 1;
    bool allIdle = now >= gDeadline;
    for (auto& c : gClients)
        if (c.state != CREATE) allIdle = false;
    return allIdle ? 1 : 0;
}

double cpuSeconds(const rusage& r) {
    return r.ru_utime.tv_sec + r.ru_utime.tv_usec / 1e6 + r.ru_stime.tv_sec + r.ru_stime.tv_usec / 1e6;
}

long rssKb() {
    long rss = 0;
    if (FILE* s = fopen("/proc/self/status", "r")) {
        char l[128];
        while (fgets(l, sizeof l, s))
            if (!strncmp(l, "VmRSS:", 6)) rss = atol(l + 6);
        fclose(s);
    }
    return rss;
}

bool readFile(const std::string& path, std::vector<uint8_t>* out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    uint8_t b[16384];
    const size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    out->assign(b, b + n);
    return true;
}

}  // namespace

int main() {
    std::string error;
    if (!parseConfig([](const char* n) -> const char* { return getenv(n); }, &gCfg, &error)) {
        fprintf(stderr, "bench: %s\n", error.c_str());
        return 2;
    }
    std::vector<uint8_t> save;
    if (!readFile(gCfg.save, &save) || !isSave(save)) {
        fprintf(stderr, "bench: %s is not a readable .d2s save\n", gCfg.save.c_str());
        return 2;
    }
    fprintf(stderr, "[config] games=%d seconds=%ld port=%d fps=%d pump=%d save=%s\n", gCfg.games, gCfg.seconds, gCfg.port, gCfg.fps,
            gCfg.pump ? 1 : 0, gCfg.save.c_str());
    gClients.resize(gCfg.games);
    for (int i = 0; i < gCfg.games; i++) {
        Client& c = gClients[i];
        c.idx = i;
        c.name = clientName(i, gCfg.port);
        c.account = "acct" + std::to_string(i);
        c.save = renamedSave(save, c.name);
    }
    rd_server_config cfg;
    rd_server_config_init(&cfg);
    cfg.data_dir = gCfg.mpqDir.c_str();
    cfg.listen_port = (uint16_t)gCfg.port;
    cfg.connections_per_ip = -1;
    cfg.raw_stream = 1;
    cfg.max_games = kMaxGames;
    rd_realm_callbacks realm = {};
    realm.validate_join = validateJoin;
    realm.load_character = loadCharacter;
    realm.save_character = saveCharacter;
    realm.on_player_enter = onEnter;
    realm.on_player_leave = onLeave;
    realm.on_tick = onTick;
    if (rd_server_create(&cfg, &realm, &gServer) != RD_OK) {
        fprintf(stderr, "bench: rd_server_create failed\n");
        return 2;
    }
    gStart = nowMs();
    gDeadline = gStart + gCfg.seconds * 1000;
    rusage r0, r1;
    getrusage(RUSAGE_SELF, &r0);
    const rd_result rr = rd_server_run(gServer);
    const double wall = (nowMs() - gStart) / 1000.0;
    getrusage(RUSAGE_SELF, &r1);
    const double cpu = cpuSeconds(r1) - cpuSeconds(r0);
    int ok = 0;
    Failures failed;
    long frames = 0, frameMs = 0, runMs = 0;
    for (auto& c : gClients) {
        ok += c.ok;
        failed.add(c.failed);
        frames += c.frames;
        frameMs += c.frameMs;
        runMs += c.sumRunMs;
    }
    printf("[bench] n=%d rr=%d wall=%.1fs passes/s=%.1f frames/s/game=%.1f cpu=%.1f%% rss=%.0fMB peak=%.0fMB runs_ok=%d bad=%ld"
           " connect_err=%ld send_err=%ld delivery_err=%ld move_timeout=%ld stuck=%ld avg_run=%.2fs\n",
           gCfg.games, (int)rr, wall, gTicks / wall, frameMs ? frames * 1000.0 / frameMs : 0.0, 100.0 * cpu / wall, rssKb() / 1024.0,
           r1.ru_maxrss / 1024.0, ok, failed.total(), failed.connect, failed.send, failed.delivery, failed.moveTimeout, failed.stuck,
           ok ? runMs / 1000.0 / ok : 0.0);
    rd_server_destroy(gServer);
    return (failed.total() == 0 && ok > 0 && rr == RD_OK) ? 0 : 1;
}
