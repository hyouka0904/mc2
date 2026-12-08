// SPDX-License-Identifier: GPL-3.0-only
// Generated maps (ROADMAP M4): see genmap.h.
#include "gen/genmap.h"
#include "gos_env.h"

#include "mclib.h"
#include "move.h"
#include "mover.h"
#include "objmgr.h"
#include "packet.h"
#include "paths.h"
#include "terrain.h"
#include "warrior.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern float scenarioTime;

namespace gen {

bool IsGeneratedMap(FitIniFile* missionFile)
{
	bool generated = false;
	if (missionFile && missionFile->seekBlock("MissionSettings") == NO_ERR)
		missionFile->readIdBoolean("GeneratedMap", generated);
	return generated;
}

namespace {

float Elevation(float x, float y)
{
	Stuff::Vector3D p(x, y, 0.0f);
	return land->getTerrainElevation(p);
}

} // namespace

void BuildMoveData()
{
	const long side = Terrain::realVerticesMapSide * MAPCELL_DIM;
	const float cell = Terrain::worldUnitsPerVertex / MAPCELL_DIM;
	const float maxGradient = tanf(kMaxSlopeDegrees * 3.14159265f / 180.0f);
	std::vector<MissionMapCellInfo> cells(side * side);
	long blocked = 0;
	for (long r = 0; r < side; r++)
		for (long c = 0; c < side; c++) {
			MissionMapCellInfo& info = cells[r * side + c];
			info = MissionMapCellInfo();
			info.terrain = MC_GRASS_TYPE;
			info.specialType = SPECIAL_NONE;
			info.specialID = -1;
			Stuff::Vector3D centre;
			land->cellToWorld(r, c, centre);
			const float h = cell * 0.5f;
			const float gx = (Elevation(centre.x + h, centre.y) - Elevation(centre.x - h, centre.y)) / cell;
			const float gy = (Elevation(centre.x, centre.y + h) - Elevation(centre.x, centre.y - h)) / cell;
			const bool edge = (r == 0) || (c == 0) || (r == side - 1) || (c == side - 1);
			info.passable = !edge && (sqrtf(gx * gx + gy * gy) <= maxGradient);
			if (!info.passable)
				blocked++;
		}
	MOVE_buildData(side, side, cells.data(), 0, NULL);
	// The editor saved what it built and the game read it back; reading
	// finishes the maps (closes the areas off the map, makes the path
	// tables), so take the same way through a temporary file.
	CreateDirectory(savePath, NULL);
	FullPathFileName tmp;
	tmp.init(savePath, "genmap_move", ".tmp");
	PacketFile out;
	if (out.create(tmp) != NO_ERR)
		STOP(("Generated map: cannot write %s", (const char*)tmp));
	out.reserve(MOVE_saveData(NULL, 0));
	MOVE_saveData(&out, 0);
	out.close();
	PacketFile in;
	if (in.open(tmp) != NO_ERR)
		STOP(("Generated map: cannot read %s", (const char*)tmp));
	MOVE_readData(&in, 0);
	in.close();
	DeleteFile(tmp);
	fprintf(stderr, "[gen] move data built: %ldx%ld cells, %ld blocked, %ld areas\n", side, side, blocked,
		GlobalMoveMap[0] ? GlobalMoveMap[0]->numAreas : -1L);
}

void TrackUnits()
{
	static const char* every = gos_Env(GosEnv::TRACK_UNITS);
	static float next = 0.0f;
	if (!every || !ObjectManager || scenarioTime < next)
		return;
	next = scenarioTime + (float)atof(every);
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || m->isDestroyed())
			continue;
		Stuff::Vector3D p = m->getPosition();
		MechWarriorPtr pilot = m->getPilot();
		fprintf(stderr, "[track] %.0f %ld %ld %.0f %.0f order %d brain %s cap %.1f cmd %ld\n", scenarioTime, i, m->getTeamId(), p.x, p.y,
			(pilot && pilot->getCurTacOrder()) ? (int)pilot->getCurTacOrder()->code : -1,
			(pilot && pilot->getBrain()) ? "yes" : "no", m->groupSpeedCap, m->getCommanderId());
	}
}

} // namespace gen
