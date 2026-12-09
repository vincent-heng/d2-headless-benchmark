// Engine reads of the benchmark (see engine_reads.h), compiled with the engine's own flags by build.sh.
// These mirror withPlayer, bot_game_frame, bot_set_frame_rate and bot_pump_pass of d2-headless-bot-api
// (https://github.com/vincent-heng/d2-headless-bot-api). They are copied rather than shared so that the
// benchmark has no dependency besides Redivivus; both must track the same pinned Redivivus commit.
// Engine paths are relative to the Redivivus "Source" folder at that commit.
#include "engine_reads.h"

#include <cstdint>
#include <cstring>

#include "Source/globals/globals.h"
#include "Source/D2Client/D2ClientStrc.h"
#include "Source/D2Client/Game/Game/SGAMEDATA.h"
#include "Source/D2Game/Game/Server.h"

// Declared in D2Common/Units/Units.h:63, which this module may not include.
namespace D2Common::Units {
void __stdcall GetCoords(struct D2UnitStrc* pUnit, POINT* pPoint);
}

namespace GS = D2Game::GAME::Server;

namespace {
// Finds a game by name and locks it, runs fn(game), unlocks. Returns `missing` when not found.
template <class F> int withGame(const char* gameName, int missing, F fn) {
    char name[32];
    strncpy(name, gameName, sizeof name - 1);
    name[sizeof name - 1] = 0;
    const uint32_t token = GS::QSERVER_FindGameTokenByName(name);
    if (!token) return missing;
    ::SGAMEDATA* pGame = GS::QSERVER_FindAndLockGame(token);
    if (!pGame) return missing;
    const int r = fn(pGame);
    GS::Unlock(pGame);
    return r;
}
}  // namespace

// Client list: pClient, pNext, szCharName, pPlayer (D2Client/D2ClientStrc.h:95,108,156).
extern "C" int bench_player_pos(const char* gameName, const char* charName, int* x, int* y) {
    return withGame(gameName, 0, [&](::SGAMEDATA* pGame) {
        for (D2ClientStrc* c = pGame->pClient; c; c = c->pNext) {
            if (!c->pPlayer || strcmp(c->szCharName, charName) != 0) continue;
            tagPOINT pt = {};
            D2Common::Units::GetCoords(c->pPlayer, &pt);
            *x = pt.x;
            *y = pt.y;
            return 1;
        }
        return 0;
    });
}

extern "C" int bench_game_frame(const char* gameName) {
    return withGame(gameName, -1, [](::SGAMEDATA* pGame) { return (int)pGame->dwGameFrame; });
}

extern "C" void bench_set_frame_rate(int fps) { GS::GAME_SetFrameRate(fps); }

// The same three calls as the server loop's own pass, so pumped frames also get their network traffic.
extern "C" void bench_pump_pass(void) {
    GS::NET_D2GS_SERVER_HandleAnyIncomingPacket();
    GS::SrvProcessAllGames(0);
    GS::QSERVER_DispatchAndCleanup(nullptr, 0);
}
