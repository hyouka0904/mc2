// SPDX-License-Identifier: GPL-3.0-only
// Two-player versus in the game (ROADMAP M7); the rules are in versus.h.
//
// Every machine reads the map's [Versus] block (VersusLoad). Only the host
// counts the units at each point and steps the bars (VersusUpdate); it sends
// the state (MCMSG_VERSUS) when a point changes and every two seconds, and
// the clients only take it (VersusApply), so the machines cannot disagree.
// The end check (code/multplyr_sync.cpp) asks VersusWinner on the host.
#ifndef COOP_VERSUS_GAME_H
#define COOP_VERSUS_GAME_H

#include "coop/versus.h"

class FitIniFile;
class aFont;
struct _NetVersus;

namespace coop {

void VersusLoad(FitIniFile* missionFile);	// after the terrain objects are loaded
void VersusEnd(void);
bool VersusActive(void);
int VersusMode(void);						// VERSUS_*; VERSUS_NONE off a versus map
const VersusState& VersusNow(void);
const VersusRules& VersusRulesNow(void);

void VersusUpdate(void);					// host: each game logic step
int VersusWinner(void);						// the side whose victory bar is full, -1
// host: resource points a player's kill earns (annihilate, neutral victims)
int VersusKillBounty(bool neutralVictim, bool mech);

// host: fills msg; true when it should go out now (changed, or 2 s passed)
bool VersusNext(struct _NetVersus& msg);
// client: the host's state
void VersusApply(const struct _NetVersus& msg);

// top of the screen: both victory bars and the points (capture), or what
// wins (annihilate)
void DrawVersusHud(aFont& font);

}  // namespace coop

#endif
