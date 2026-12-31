//***************************************************************************
// The parts of a mission's world that a new mission (Mission::init) and a
// quick load (Mission::load) build the same way. Each caller keeps its own
// order and fills in what differs: a new mission reads teams, scripts, pilots
// and units from the map, a load reads them from the save.
//***************************************************************************

#ifndef MISSIONWORLD_H
#define MISSIONWORLD_H

class FitIniFile;
class PacketFile;
class Mission;

namespace missionworld {

// Reads data/missions/gamesys.fit (ranges, difficulty, mines, smoke, fire,
// what the mover classes need) into the game's constants. Returns what a
// forest cell costs to cross.
long ReadGameRules (void);

// The map's sky, 1 to 21; 1 when the file names none.
long ReadSkyNumber (FitIniFile& file);

// Craters, objects and collisions.
void StartObjects (FitIniFile* file);

// The ground of missionName, from pakFile. The texture's name comes from the
// mission's own file: a map may borrow another map's.
void StartTerrain (PacketFile& pakFile, FitIniFile* missionFile, float loadShare);

// Call it once the movement data is read.
void ConnectMovement (long forestMoveCost);

void StartWeatherAndCamera (FitIniFile* file);

// Gives mission its screen; pakFile has the tactical map. Comes last: it also
// builds the movers' cell tables and drops what only the start needed.
void StartInterface (Mission& mission, PacketFile& pakFile);

} // namespace missionworld

#endif
