// SPDX-License-Identifier: GPL-3.0-only
// Fog of war (M4 G9). On for maps whose .fit says
// [MissionSettings] b FogOfWar = TRUE (every generated map).
//
// - explored: one grid per team, kept by the host (or the single player):
//   every half game second each player unit marks the vertices within its
//   sensor range. The host sends the changed rows (MCMSG_FOG); clients only
//   take what the host sends, so every machine agrees on what is explored
//   (the recon objectives of M5 read it).
// - visible: each machine's own, from its team's units now; only drawn.
// - drawing: never explored is black (buildings and trees there hidden),
//   explored but not in sight is dimmed, in sight is normal
//   (mclib/terrfog.h). Enemy units already show only when in contact.
#ifndef COOP_FOG_H
#define COOP_FOG_H

class FitIniFile;
struct _NetFogRows;

namespace coop {

void FogBeginMission (FitIniFile* missionFile);  // after the terrain objects are loaded
void FogEndMission (void);
bool FogEnabled (void);
void FogUpdate (void);                           // each game logic step

// explored share of a team's grid in thousandths; -1 without fog of war
int FogExploredPermille (long team);
// is the vertex under a world point explored by the team (always true without fog)
bool FogExplored (long team, float x, float y);

// host: the next message of rows to send; false when nothing is left this round
bool FogNextRows (struct _NetFogRows& msg);
// client: rows from the host
void FogApplyRows (const struct _NetFogRows& msg);

} // namespace coop

#endif
