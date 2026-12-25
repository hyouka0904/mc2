// SPDX-License-Identifier: GPL-3.0-only
// Map generator (ROADMAP M4 G1-G8): terrain, colours, roads, buildings,
// enemy force and objectives from a seed, a difficulty and a mode.
//
// Everything here is integer arithmetic on purpose: the same MapSpec gives
// the same bytes on every compiler and processor, so in a LAN game every
// machine makes the map itself from the name the host chose, and the map's
// GUID (a hash of all its content, checked by the room before a player may
// get ready) proves they made the same one. No engine code is used, so the
// unit tests run the generator alone (tests/unit/test_mapgen.cpp).
//
// The engine side (code/gen/mapinstall.cpp) writes the files into the user
// folder and serves them as data/missions/<name>.* when the game asks.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gen {

enum MapMode {
	MAP_ASSAULT = 0,	// destroy targets (and a commander), then extraction
	MAP_DEFENSE = 1,	// hold the base against waves until the time is up
	MAP_ESCORT = 2,		// M5 K1: bring a convoy along the road to the depot
	MAP_SALVAGE = 3,	// M5 K2: recover disabled mechs, then extraction
	MAP_RECON = 4,		// M5 K3: map a share of the area in time, then extraction
	MAP_CAPTURE = 5,	// M7: two bases and capture points (versus)
	MAP_ANNIHILATE = 6,	// M7: two bases, pirates between them (versus)
	NUM_MAP_MODES
};

enum Template {
	TEMPLATE_PLAINS = 0,
	TEMPLATE_HILLS,
	TEMPLATE_CANYON,
	TEMPLATE_VALLEY,
	TEMPLATE_PLATEAU,
	NUM_TEMPLATES
};

struct MapSpec {
	uint32_t	seed = 1;
	int			difficulty = 1;		// level of a run, 1 and up (G6)
	int			mode = MAP_ASSAULT;
	bool		rogue = false;		// M6: a level of a roguelike run (assault or defense only)
};

// Map names: "gen1_<mode letter><seed, 8 hex digits>_<difficulty, 2 digits>",
// for example gen1_a0000002a_03 (17 characters; the room allows 24). Mode
// letters: a assault, d defense, e escort, s salvage, r recon, v capture
// and w annihilation (M7 versus, two players); x and z are
// the assault and defense maps as a level of a roguelike run (M6: the room
// plays rogue_assault / rogue_defense on them). The game's file names are
// lower case: no letter may differ from another by case alone.
std::string MapName(const MapSpec& spec);
bool ParseMapName(const char* name, MapSpec& spec);

const int kSide = 120;				// vertices per side
const int kCellsPerVertex = 3;
const int kCellSide = kSide * kCellsPerVertex;
const int kWorldPerVertex = 128;
const int kHalf = kSide * kWorldPerVertex / 2;	// the map spans -kHalf..kHalf
const int kColorMapSide = 1536;		// 12.8 pixels per vertex, as the originals
const int kTacMapSide = 128;
const int kEnemyTeam = 7;			// code/coop/coopmission.h
const int kAllyCommander = 6;		// code/coop/coopmission.h
const int kRivalCommander = 5;		// M7: a versus side's AI lance (code/coop/coopmission.h)
const int kPlayerSlots = 4;

struct Point {
	int		r = 0, c = 0;			// cell (row from the north, column from the west)
};

struct Building {
	int		type = 0;				// object type (object2.pak)
	Point	cell;
	int		team = kEnemyTeam;
	int		parent = -1;			// index of the controlling building
	int		rotation = 0;			// degrees
};

struct Unit {
	int			object = 0;			// object number
	const char*	csv = "";
	const char*	profile = "";
	const char*	pilot = "PMWRegular";
	const char*	brain = "CoopGuard";
	Point		cell;
	int			tier = 1;			// loaded for this many players and more
	int			radius = 500;		// engage radius
	int			trigger = -1;		// CoopWave: objective whose completion sends it
	Point		target;				// CoopWave: where it goes
	bool		mech = false;
	bool		elite = false;
	bool		ally = false;			// M5: the players' side, run by the host (the convoy)
	bool		wreck = false;			// M5: starts disabled, to be recovered
	int			rival = -1;				// M7: the AI lance of this versus side, loaded when no player has it
};

struct Condition {
	enum Kind { DESTROY_STRUCTURE, DESTROY_UNIT, MOVE_MECHS_TO_AREA, FLAG_SET, ELAPSED_TIME, MOVE_ANY_TO_AREA };
	Kind	kind = DESTROY_STRUCTURE;
	int		ref = -1;				// building or unit index
	Point	at;						// area centre
	int		radius = 500;
	int		seconds = 0;
	std::string flag;
};

struct Objective {
	int		team = 0;				// M7: versus maps give each side its own
	int		titleString = 0;		// resource string id (title and description)
	int		priority = 1;			// 1 primary, 2 optional
	bool	hidden = false;			// a trigger the players do not see
	bool	marker = false;
	Point	markerAt;
	std::string activateFlag;		// inactive until this flag is set
	std::string setFlag;			// set when done
	int		messageString = 0;		// shown when done
	int		points = 0;
	std::vector<Condition> conditions;
	std::vector<Condition> failures;// the objective fails when all of these hold
	std::string model;				// briefing model (appearance name) and its object type
	int		modelType = 0;
};

struct GeneratedMap {
	MapSpec		spec;
	std::string	name;
	int			attempts = 0;		// seeds tried until the map passed the checks
	int			templ = 0;			// main landform
	std::vector<int32_t> height;	// kSide*kSide vertices, 1/16 world unit
	std::vector<uint8_t> passable;	// kCellSide*kCellSide cells, 1 = walkable
	std::vector<uint8_t> road;		// kSide*kSide vertices, 1 = road
	Point		spawn, extract;
	std::vector<Point> sites;		// enemy bases
	std::vector<Building> buildings;
	std::vector<Unit> units;
	std::vector<Objective> objectives;
	int			extractObjective = -1;
	int			extractSeconds = 0;
	// M5 goals ([CoopMission], code/coop/coopgoals.h)
	std::vector<Point> route;		// escort: the convoy's route, spawn to depot
	int			escortNeeded = 0;
	int			salvageNeeded = 0;
	int			reconPermille = 0;
	int			reconSeconds = 0;
	int			reachableCells = 0;
	// M6 R8 wave defense: the hidden objectives that send wave w and report it beaten,
	// and the buildings to protect (indices)
	std::vector<int> waveObjectives, clearedObjectives;
	std::vector<int> protect;
	// M7 versus: the second side's drop zone (spawn is the first's) and the
	// capture points, the two bases first ([Versus], code/coop/versus.h)
	Point		spawn2;
	struct VersusPoint {
		Point	at;
		int		base = -1;				// the side whose base it is, -1 neutral
	};
	std::vector<VersusPoint> versusPoints;
	uint8_t		guid[16] = {};		// hash of all the content
};

// Builds the map: G1 heights, G2 roads and pads, G3 passability (flood fill;
// repaired by roads, else the next seed, up to 8 tries), G4 buildings and
// enemy force, G5 objectives, G6 difficulty. False (with a reason) when no
// try passed.
bool Generate(const MapSpec& spec, GeneratedMap& out, std::string* error = nullptr);

// World position of a cell's centre (exact to 1/3 world unit, as text).
float CellX(const Point& p);
float CellY(const Point& p);
// Height at a cell's centre in world units.
float CellHeight(const GeneratedMap& map, const Point& p);

// The map's files. The .fit takes its light, camera and weather from the
// original mc2_m01; the .pak stores every packet raw (no compressor whose
// output could differ between builds).
std::vector<uint8_t> PakFile(const GeneratedMap& map);
std::string FitFile(const GeneratedMap& map);
std::vector<uint8_t> ColorMapTga(const GeneratedMap& map);
std::vector<uint8_t> PassabilityFile(const GeneratedMap& map);

// M6 R3: a roguelike level (spec.rogue) has its own shop, a purchase file
// <map name>shop.fit: kShopSize 'Mechs, two of them common, the others drawn
// by rarity with weights that grow with the level. Every machine makes the
// same shop from the map's name. A player's own shop (coop::RunShopSalt:
// their place in the run and their rerolls) is <map name>shop<salt, 2 hex
// digits>.fit; salt 0 is the level's shop.
const int kShopSize = 6;
int ShopWeight(int tier, int level);	// tiers 0 common .. 3 legendary
std::vector<std::string> ShopMechs(const MapSpec& spec, int salt = 0);
std::string ShopName(const std::string& mapName, int salt);
std::string ShopName(const GeneratedMap& map);
std::string ShopFile(const GeneratedMap& map, int salt = 0);

// 32-bit hash of everything the map is made of (heights, passability,
// buildings, units, objectives): the same on every machine for one MapSpec.
uint32_t ContentHash(const GeneratedMap& map);

// The G6 curve for level n (1 and up).
int EnemyBudget(int level);			// points for one player
int ElitePercent(int level);
int ReinforcementWaves(int level);
int RogueDefenseWaves(int level);	// M6 R8: waves of a roguelike defense level
const int kWaveFirst = 45;			// seconds before the first wave
const int kWaveBreak = 30;			// seconds between a wave beaten and the next
const int kWaveLimit = 180;			// a wave not beaten by then: the next comes anyway

} // namespace gen
