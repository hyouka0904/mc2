// SPDX-License-Identifier: GPL-3.0-only
// Generated maps (ROADMAP M4). A map written by a program instead of the
// editor (code/gen/mapgen.cpp, scripts/genmap_poc.py) says so in its .fit
// ([MissionSettings] b GeneratedMap = TRUE) and carries no movement data:
// the game builds it from the heights when the mission loads.
#pragma once

class FitIniFile;

namespace gen {

// Slopes steeper than this cannot be walked. The original maps agree: about
// 9 cells in 10 are passable below 30 degrees, 1 in 10 at 35-40, none above
// 50 (mc2_m01, mc2_05).
const float kMaxSlopeDegrees = 33.0f;

bool IsGeneratedMap(FitIniFile* missionFile);

// After the terrain loads (land) and MOVE_init: fills GameMap and the
// global move maps as the editor's save would have. A map from the
// generator brings data/missions/<name>.pass, its walkable cells; other
// generated maps (scripts/genmap_poc.py) are walkable below kMaxSlopeDegrees.
void BuildMoveData(const char* missionName);

// Test aid: MC2_TRACK_UNITS=<seconds> logs every mover's position
// ("[track] <time> <number> <team> <x> <y> order ...") every <seconds> of mission time.
void TrackUnits();

// Test aid: tells an input script where the unit it waits for is drawn
// ('point unit', gos_script.h). Call where the mouse picks its target.
void FindScriptUnit();

} // namespace gen
