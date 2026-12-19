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
#include <cstring>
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

namespace {

// The map generator's own passability (code/gen/mapgen.cpp, "MC2PASS1"):
// the same cells it checked, made with integer arithmetic, so every machine
// of a LAN game agrees on them. Empty when the map has none.
std::vector<unsigned char> ReadPassability(const char* missionName, long side)
{
	std::vector<unsigned char> out;
	if (!missionName || !*missionName)
		return out;
	FullPathFileName name;
	name.init(missionPath, missionName, ".pass");
	if (!fileExists(name))
		return out;
	File f;
	if (f.open(name) != NO_ERR)
		return out;
	const long size = f.fileSize();
	std::vector<unsigned char> data(size > 0 ? size : 0);
	if (size > 0)
		f.read(data.data(), size);
	f.close();
	const long want = 12 + side * side;
	unsigned long fileSide = 0;
	if (size == want && memcmp(data.data(), "MC2PASS1", 8) == 0) {
		fileSide = data[8] | (data[9] << 8) | (data[10] << 16) | ((unsigned long)data[11] << 24);
		if ((long)fileSide == side)
			out.assign(data.begin() + 12, data.end());
	}
	if (out.empty())
		fprintf(stderr, "[gen] %s.pass does not fit this map (%ld bytes); using the slopes\n", missionName, size);
	return out;
}

} // namespace

void BuildMoveData(const char* missionName)
{
	const long side = Terrain::realVerticesMapSide * MAPCELL_DIM;
	const float cell = Terrain::worldUnitsPerVertex / MAPCELL_DIM;
	const float maxGradient = tanf(kMaxSlopeDegrees * 3.14159265f / 180.0f);
	const std::vector<unsigned char> given = ReadPassability(missionName, side);
	std::vector<MissionMapCellInfo> cells(side * side);
	long blocked = 0;
	for (long r = 0; r < side; r++)
		for (long c = 0; c < side; c++) {
			MissionMapCellInfo& info = cells[r * side + c];
			info = MissionMapCellInfo();
			info.terrain = MC_GRASS_TYPE;
			info.specialType = SPECIAL_NONE;
			info.specialID = -1;
			if (!given.empty()) {
				info.passable = given[r * side + c] != 0;
				blocked += info.passable ? 0 : 1;
				continue;
			}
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
	fprintf(stderr, "[gen] move data built%s: %ldx%ld cells, %ld blocked, %ld areas\n",
		given.empty() ? "" : " from the generator's passability", side, side, blocked,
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
