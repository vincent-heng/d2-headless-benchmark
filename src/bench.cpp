// Density and speed benchmark: N games in one server process (one character each, joining and
// walking in loops), optional faster-than-real-time frame rate.
// Env: D2_MPQ_DIR, RD_D2S (base save), RD_N (games, max 7), RD_SECONDS, RD_PORT,
//      RD_FPS (engine frame rate, default 25), RD_PUMP=1 (extra frame passes inside on_tick).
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
#include <vector>

extern "C" int poc_player_pos(const char*, const char*, int*, int*);
extern "C" int poc_game_frame(const char*);
extern "C" void poc_set_fps(int);
extern "C" int poc_run_frames(void);

static long nowMs() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static const uint32_t kHash = 0x5eed1234u;

enum St { CREATE, CONNECT, LOGON, WAIT_LOAD, WAIT_PLAYER, WAIT_MOVE, LEAVE };
struct Client {
    int idx = 0, st = CREATE, stTicks = 0, sock = -1, runs = 0, ok = 0, bad = 0;
    char name[17] = {}, acct[16] = {}, game[16] = {};
    std::vector<uint8_t> save;
    rd_game_id gid = 0;
    bool entered = false, left = false, loadPending = false;
    rd_request_id req = 0;
    int x0 = 0, y0 = 0, tx = 0, ty = 0, x = 0, y = 0;
    long moveMs = 0, runStartMs = 0, sumRunMs = 0, lastSampleMs = 0;
    int lastFrame = -1;
    long frames = 0, frameMs = 0;
};
static std::vector<Client> C;
static rd_server* gServer;
static int gN = 1, gPump = 0;
static long gSecs = 20, gStart = 0, gTicks = 0, gDeadline = 0;
static uint16_t gPort = 4123;

static Client* byName(const char* n) { for (auto& c : C) if (!strcmp(c.name, n)) return &c; return nullptr; }

static int32_t RD_CALL validateJoin(void*, const rd_join_request* r, rd_join_grant* g) {
    Client* c = byName(r->char_name);
    if (!c || r->game_id != c->gid || r->game_hash != kHash) return 0;
    strcpy(g->account_name, c->acct);
    return 1;
}
static void RD_CALL loadCharacter(void*, const rd_character_request* r) {
    if (Client* c = byName(r->char_name)) { c->req = r->request_id; c->loadPending = true; }
}
static void RD_CALL saveCharacter(void*, const rd_character_save*) {}
static void RD_CALL onEnter(void*, const rd_player_info* p) { if (Client* c = byName(p->char_name)) c->entered = true; }
static void RD_CALL onLeave(void*, const rd_player_info* p) { if (Client* c = byName(p->char_name)) c->left = true; }

static void drain(Client& c) { uint8_t b[4096]; while (recv(c.sock, b, sizeof b, 0) > 0) {} }
static void send_(Client& c, const uint8_t* p, size_t n) { if (send(c.sock, p, n, 0) != (ssize_t)n) c.bad++; }

static void resetRun(Client& c) {
    if (c.sock >= 0) { close(c.sock); c.sock = -1; }
    c.entered = c.left = c.loadPending = false; c.lastFrame = -1;
    c.runs++; c.st = CREATE; c.stTicks = 0;
}

static void step(Client& c) {
    c.stTicks++;
    if (c.sock >= 0) drain(c);
    if (c.loadPending) {
        c.loadPending = false;
        if (rd_character_deliver(gServer, c.req, c.save.data(), (uint32_t)c.save.size()) != RD_OK) c.bad++;
    }
    const long now = nowMs();
    if (c.st != CREATE && now - c.runStartMs > 30000) {  // a run stuck for 30 s
        c.bad++; rd_game_close(gServer, c.gid); resetRun(c); return;
    }
    switch (c.st) {
    case CREATE: {
        if (now >= gDeadline) return;  // no new run after the deadline
        rd_game_params p = {};
        snprintf(c.game, sizeof c.game, "g%d_%d", c.idx, c.runs);
        p.name = c.game; p.expansion = 1;
        rd_result r = rd_game_create(gServer, &p, &c.gid);
        if (r != RD_OK) return;  // retry on a later pass
        c.runStartMs = now; c.st = CONNECT; c.stTicks = 0;
        break;
    }
    case CONNECT: {
        sockaddr_in a = {};
        a.sin_family = AF_INET; a.sin_port = htons(gPort); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        c.sock = socket(AF_INET, SOCK_STREAM, 0);
        if (connect(c.sock, (sockaddr*)&a, sizeof a) != 0) { close(c.sock); c.sock = -1; c.bad++; return; }
        int one = 1; setsockopt(c.sock, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
        fcntl(c.sock, F_SETFL, fcntl(c.sock, F_GETFL) | O_NONBLOCK);
        c.st = LOGON; c.stTicks = 0;
        break;
    }
    case LOGON:
        if (c.stTicks >= 5) {
            uint8_t a[37] = {};
            a[0] = 0x68; memcpy(a + 1, &kHash, 4); a[5] = (uint8_t)c.gid; a[6] = (uint8_t)(c.gid >> 8);
            a[7] = c.save[0x28]; a[8] = 0x0e; memcpy(a + 0x15, c.name, strlen(c.name));
            send_(c, a, sizeof a);
            c.st = WAIT_LOAD; c.stTicks = 0;
        }
        break;
    case WAIT_LOAD:
        if (c.stTicks >= 25) { const uint8_t j = 0x6b; send_(c, &j, 1); c.st = WAIT_PLAYER; c.stTicks = 0; }
        break;
    case WAIT_PLAYER:
        if (c.entered && c.stTicks > 10) {
            int ex, ey;
            if (!poc_player_pos(c.game, c.name, &ex, &ey)) break;
            c.x0 = c.x = ex; c.y0 = c.y = ey; c.tx = ex + 6; c.ty = ey + 2;
            uint8_t m[5] = {0x03, (uint8_t)c.tx, (uint8_t)(c.tx >> 8), (uint8_t)c.ty, (uint8_t)(c.ty >> 8)};
            send_(c, m, sizeof m);
            c.moveMs = now; c.st = WAIT_MOVE; c.stTicks = 0;
        }
        break;
    case WAIT_MOVE: {
        int ex, ey;
        if (poc_player_pos(c.game, c.name, &ex, &ey)) { c.x = ex; c.y = ey; }
        const bool near_ = (c.x - c.tx) * (c.x - c.tx) + (c.y - c.ty) * (c.y - c.ty) <= 9 && (c.x != c.x0 || c.y != c.y0);
        if (near_ || now - c.moveMs > 8000) {
            if (near_) c.ok++; else c.bad++;
            c.sumRunMs += now - c.runStartMs;
            const uint8_t l = 0x69; send_(c, &l, 1);
            c.st = LEAVE; c.stTicks = 0;
        }
        break;
    }
    case LEAVE:
        if (c.left || c.stTicks > 25 * 5) { rd_game_close(gServer, c.gid); resetRun(c); }
        break;
    }
    // frame rate sample, about once a second per running game
    if (c.st >= WAIT_LOAD && now - c.lastSampleMs >= 1000) {
        int f = poc_game_frame(c.game);
        if (f >= 0 && c.lastFrame >= 0 && c.lastSampleMs) { c.frames += f - c.lastFrame; c.frameMs += now - c.lastSampleMs; }
        if (f >= 0) { c.lastFrame = f; c.lastSampleMs = now; }
    }
}

static int32_t RD_CALL onTick(void*) {
    gTicks++;
    static bool fpsSet = false;
    if (!fpsSet) { fpsSet = true; if (getenv("RD_FPS")) poc_set_fps(atoi(getenv("RD_FPS"))); }
    for (auto& c : C) step(c);
    if (gPump) { const long t0 = nowMs(); while (nowMs() - t0 < 25) { poc_run_frames(); usleep(300); } }
    if (nowMs() > gDeadline + 8000) return 1;
    bool allIdle = nowMs() >= gDeadline;
    for (auto& c : C) if (c.st != CREATE) allIdle = false;
    return allIdle ? 1 : 0;
}

int main() {
    const char* dir = getenv("D2_MPQ_DIR"); const char* d2s = getenv("RD_D2S");
    if (!dir || !d2s) { fprintf(stderr, "set D2_MPQ_DIR and RD_D2S\n"); return 2; }
    if (getenv("RD_N")) gN = atoi(getenv("RD_N"));
    if (getenv("RD_SECONDS")) gSecs = atol(getenv("RD_SECONDS"));
    if (getenv("RD_PORT")) gPort = (uint16_t)atoi(getenv("RD_PORT"));
    gPump = getenv("RD_PUMP") != nullptr;
    FILE* f = fopen(d2s, "rb"); if (!f) { perror(d2s); return 2; }
    uint8_t b[16384]; size_t n = fread(b, 1, sizeof b, f); fclose(f);
    C.resize(gN);
    for (int i = 0; i < gN; i++) {
        Client& c = C[i];
        c.idx = i; snprintf(c.name, sizeof c.name, "Bot%c%c", (char)('a' + i), (char)('a' + (gPort - 4100) % 26)); snprintf(c.acct, sizeof c.acct, "acct%d", i);
        c.save.assign(b, b + n);
        memset(c.save.data() + 0x14, 0, 16); memcpy(c.save.data() + 0x14, c.name, strlen(c.name));
        memset(c.save.data() + 0x0c, 0, 4);
        uint32_t s = 0; for (uint8_t x : c.save) s = ((s << 1) | (s >> 31)) + x;  // d2s checksum
        memcpy(c.save.data() + 0x0c, &s, 4);
    }
    rd_server_config cfg; rd_server_config_init(&cfg);
    cfg.data_dir = dir; cfg.listen_port = gPort; cfg.connections_per_ip = -1; cfg.raw_stream = 1;
    cfg.max_games = 7;
    rd_realm_callbacks realm = {};
    realm.validate_join = validateJoin; realm.load_character = loadCharacter; realm.save_character = saveCharacter;
    realm.on_player_enter = onEnter; realm.on_player_leave = onLeave; realm.on_tick = onTick;
    if (rd_server_create(&cfg, &realm, &gServer) != RD_OK) { fprintf(stderr, "create failed\n"); return 2; }
    gStart = nowMs(); gDeadline = gStart + gSecs * 1000;
    rusage r0; getrusage(RUSAGE_SELF, &r0);
    rd_result rr = rd_server_run(gServer);
    const double wall = (nowMs() - gStart) / 1000.0;
    rusage r1; getrusage(RUSAGE_SELF, &r1);
    double cpu = (r1.ru_utime.tv_sec - r0.ru_utime.tv_sec) + (r1.ru_utime.tv_usec - r0.ru_utime.tv_usec) / 1e6
               + (r1.ru_stime.tv_sec - r0.ru_stime.tv_sec) + (r1.ru_stime.tv_usec - r0.ru_stime.tv_usec) / 1e6;
    long rss = 0; if (FILE* s = fopen("/proc/self/status", "r")) { char l[128]; while (fgets(l, sizeof l, s)) if (!strncmp(l, "VmRSS:", 6)) rss = atol(l + 6); fclose(s); }
    int ok = 0, bad = 0; long fr = 0, frMs = 0, runMs = 0;
    for (auto& c : C) { ok += c.ok; bad += c.bad; fr += c.frames; frMs += c.frameMs; runMs += c.sumRunMs; }
    printf("[bench] n=%d rr=%d wall=%.1fs passes/s=%.1f frames/s/game=%.1f cpu=%.1f%% rss=%.0fMB peak=%.0fMB runs_ok=%d bad=%d avg_run=%.2fs\n",
           gN, (int)rr, wall, gTicks / wall, frMs ? fr * 1000.0 / frMs : 0.0, 100.0 * cpu / wall, rss / 1024.0, r1.ru_maxrss / 1024.0,
           ok, bad, ok ? runMs / 1000.0 / ok : 0.0);
    rd_server_destroy(gServer);
    return (bad == 0 && ok > 0 && rr == RD_OK) ? 0 : 1;
}
