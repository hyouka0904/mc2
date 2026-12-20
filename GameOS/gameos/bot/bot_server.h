// SPDX-License-Identifier: GPL-3.0-only
#ifndef GAMEOS_BOT_SERVER_H
#define GAMEOS_BOT_SERVER_H

// The game's side of proto/mc2api.proto (M8 A3): a TCP server on 127.0.0.1
// for one client at a time, polled by the main loop (gameosmain.cpp), no
// threads. Started by -bot-port.
//
// The game starts in lockstep (the game logic waits until a client sends
// Step, so a bot sees every step from the first one); Resume, or the client
// leaving, lets it run on its own. In lockstep, after a Step request the
// main loop runs exactly the requested number of game logic steps
// (stepBudget), reporting each with stepRan; the last one sends StepDone. Until the next Step the game logic stands still
// and the window keeps drawing. Requests are read only while no step is
// running, so they are answered in order.

#include <stdint.h>

namespace bot_server {

bool start(uint16_t port, const char* version, uint32_t step_us);
void stop();
bool running();

// Top of each drawn frame: accept a client, answer its requests.
void poll(uint64_t tick);
bool lockstep();
uint32_t stepBudget();          // logic steps still to run for the last Step
void stepRan(uint64_t tick);    // after each logic step in lockstep
bool quitRequested();
// The game wants to quit (a mission started with -mission has ended, say):
// while a client holds the game logic, keep answering it so it can read
// the end (Step fails: the game has ended) until it quits or leaves, or
// sends nothing for 30 seconds. Returns true while it holds the exit;
// closing at once would reset the connection and lose the last answer.
bool holdExit(uint64_t tick);

} // namespace bot_server

#endif
