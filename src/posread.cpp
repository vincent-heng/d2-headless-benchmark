// In-process read of a player's position through the engine's own structs.
// Compiled with the engine's flags (build.sh), called from the server thread (on_tick).
#include <cstdint>
#include <cstring>

#include "Source/globals/globals.h"
#include "Source/D2Client/D2ClientStrc.h"
#include "Source/D2Client/Game/Game/SGAMEDATA.h"
#include "Source/D2Game/Game/Server.h"
namespace D2Common::Units { void __stdcall GetCoords(struct D2UnitStrc* pUnit, POINT* pPoint); }

namespace GS = D2Game::GAME::Server;

// 1 when the player's unit was found; its tile-pixel coordinates are returned in *x, *y.
extern "C" int poc_player_pos(const char* gameName, const char* charName, int* x, int* y) {
    char name[32];
    strncpy(name, gameName, sizeof name - 1);
    name[sizeof name - 1] = 0;
    const uint32_t token = GS::QSERVER_FindGameTokenByName(name);
    if (!token) return 0;
    ::SGAMEDATA* pGame = GS::QSERVER_FindAndLockGame(token);
    if (!pGame) return 0;
    int found = 0;
    for (D2ClientStrc* c = pGame->pClient; c; c = c->pNext) {
        if (c->pPlayer && strcmp(c->szCharName, charName) == 0) {
            tagPOINT pt = {};
            D2Common::Units::GetCoords(c->pPlayer, &pt);
            *x = pt.x; *y = pt.y; found = 1;
        }
    }
    GS::Unlock(pGame);
    return found;
}

// Current frame counter of a running game, -1 when not found.
extern "C" int poc_game_frame(const char* gameName) {
    char name[32];
    strncpy(name, gameName, sizeof name - 1);
    name[sizeof name - 1] = 0;
    const uint32_t token = GS::QSERVER_FindGameTokenByName(name);
    if (!token) return -1;
    ::SGAMEDATA* pGame = GS::QSERVER_FindAndLockGame(token);
    if (!pGame) return -1;
    const int f = pGame->dwGameFrame;
    GS::Unlock(pGame);
    return f;
}

// Speed experiments: the engine's frame rate (25 by default; the frame period is 1000/n ms, whole
// milliseconds) and one extra pass of the game loop (one frame per call when one is due).
extern "C" void poc_set_fps(int fps) { GS::GAME_SetFrameRate(fps); }
extern "C" int poc_run_frames(void) { return GS::SrvProcessAllGames(0); }
