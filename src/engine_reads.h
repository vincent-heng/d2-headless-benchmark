// Engine reads of the benchmark, implemented in engine_reads.cpp (the only file compiled with the
// engine's headers and flags). All of them run on the server thread, from on_tick.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 1 when the player's unit was found, with its engine coordinates in *x, *y; 0 otherwise.
int bench_player_pos(const char* gameName, const char* charName, int* x, int* y);
// Frame counter of a running game, -1 when the game is not found.
int bench_game_frame(const char* gameName);
// Engine frame rate (25 by default); the frame period is 1000 / fps whole milliseconds.
void bench_set_frame_rate(int fps);
// One extra server pass: network in, at most one game frame (when one is due), network out.
void bench_pump_pass(void);

#ifdef __cplusplus
}
#endif
