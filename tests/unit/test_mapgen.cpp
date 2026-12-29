// SPDX-License-Identifier: GPL-3.0-only
// Map generator (code/gen/mapgen.h): every seed passes, one seed gives one
// map, and a fixed seed's map does not change by accident (the golden: when
// the generator changes on purpose, update kGolden; LAN games compare the
// map's GUID, so a changed map is refused by players on an older build).
#include "mc2test.h"
#include "gen/mapgen.h"

#include <future>
#include <cstdio>
#include <cstring>
#include <string>

using namespace gen;

static MapSpec Spec(uint32_t seed, int difficulty, int mode)
{
	MapSpec s;
	s.seed = seed;
	s.difficulty = difficulty;
	s.mode = mode;
	return s;
}

TEST(names_round_trip)
{
	MapSpec s = Spec(0x2a, 3, MAP_DEFENSE), back;
	CHECK_EQ(MapName(s), std::string("gen1_d0000002a_03"));
	CHECK(ParseMapName("gen1_d0000002a_03", back));
	CHECK_EQ(back.seed, 0x2au);
	CHECK_EQ(back.difficulty, 3);
	CHECK_EQ(back.mode, (int)MAP_DEFENSE);
	const char* modes = "adesrvw";	// assault, defense, escort, salvage, recon, capture, annihilate
	for (int mode = 0; mode < NUM_MAP_MODES; mode++) {
		std::string name = MapName(Spec(7, 2, mode));
		CHECK_EQ(name[5], modes[mode]);
		CHECK(ParseMapName(name.c_str(), back));
		CHECK_EQ(back.mode, mode);
	}
	// roguelike levels (M6): x assault, z defense
	CHECK(ParseMapName("gen1_x0000002a_03", back));
	CHECK(back.rogue);
	CHECK_EQ(back.mode, (int)MAP_ASSAULT);
	CHECK_EQ(MapName(back), std::string("gen1_x0000002a_03"));
	CHECK(ParseMapName("gen1_z0000002a_03", back));
	CHECK_EQ(back.mode, (int)MAP_DEFENSE);
	CHECK(!ParseMapName("gen1_q0000002a_03", back));
	CHECK(!ParseMapName("gen1_A0000002a_03", back));
	CHECK(!ParseMapName("gen1_a0000002A_03", back));
	CHECK(!ParseMapName("gen1_a0000002a_00", back));
	CHECK(!ParseMapName("coop01", back));
	CHECK(!ParseMapName(nullptr, back));
}

TEST(difficulty_curve)
{
	CHECK_EQ(EnemyBudget(1), 60);
	CHECK(EnemyBudget(2) == 70);
	CHECK(EnemyBudget(10) > EnemyBudget(9));
	CHECK_EQ(ElitePercent(1), 5);
	CHECK_EQ(ElitePercent(3), 13);
	CHECK_EQ(ElitePercent(20), 45);
	CHECK_EQ(ReinforcementWaves(1), 1);
	CHECK_EQ(ReinforcementWaves(2), 1);
	CHECK_EQ(ReinforcementWaves(3), 2);
	CHECK_EQ(ReinforcementWaves(9), 5);
}

static bool Reachable(const GeneratedMap& m, const Point& p)
{
	return m.passable[p.r * kCellSide + p.c] != 0;
}

// G3, M5: a hundred seeds of each mode at rising difficulty all pass the checks
TEST(hundred_seeds_pass)
{
	int retries = 0;
	// A seed's modes are generated at the same time (this is the longest unit
	// test), then checked one after another
	struct Made {
		GeneratedMap map;
		std::string why;
		bool ok;
	};
	for (uint32_t seed = 1; seed <= 100; seed++) {
		std::vector<std::future<Made>> made;
		for (int mode = 0; mode < NUM_MAP_MODES; mode++)
			made.push_back(std::async(std::launch::async, [=] {
				Made r;
				r.ok = Generate(Spec(seed * 7919u, 1 + (int)(seed % 10), mode), r.map, &r.why);
				return r;
			}));
		for (int mode = 0; mode < NUM_MAP_MODES; mode++) {
			const Made result = made[mode].get();
			const GeneratedMap& m = result.map;
			const std::string& why = result.why;
			const bool ok = result.ok;
			if (!ok)
				fprintf(stderr, "seed %u mode %d: %s\n", seed, mode, why.c_str());
			CHECK(ok);
			if (!ok)
				continue;
			retries += m.attempts - 1;
			CHECK(Reachable(m, m.spawn));
			CHECK(Reachable(m, m.extract));
			for (const Point& s : m.sites)
				CHECK(Reachable(m, s));
			CHECK(!m.units.empty());
			CHECK(m.units.size() <= 64);
			CHECK(!m.objectives.empty());
			int primaries = 0;
			for (const Objective& o : m.objectives)
				primaries += (o.priority == 1) ? 1 : 0;
			CHECK(primaries >= 1);
			if (mode == MAP_ASSAULT)
				CHECK(m.extractObjective >= 0);
			// M5: the convoy, the wrecks and the mapping goal are there
			int allies = 0, wrecks = 0;
			for (const Unit& u : m.units) {
				allies += u.ally ? 1 : 0;
				wrecks += u.wreck ? 1 : 0;
			}
			CHECK_EQ(allies > 0, mode == MAP_ESCORT);
			CHECK_EQ(wrecks > 0, mode == MAP_SALVAGE);
			if (mode == MAP_ESCORT) {
				CHECK(m.route.size() >= 2);
				CHECK(m.escortNeeded >= 1 && m.escortNeeded <= allies);
				for (const Point& p : m.route)
					CHECK(Reachable(m, p));
			}
			if (mode == MAP_SALVAGE)
				CHECK(m.salvageNeeded >= 1 && m.salvageNeeded < wrecks);
			CHECK_EQ(m.reconPermille > 0, mode == MAP_RECON);
			// M7: two bases, each side's objective is the other's headquarters
			const bool versus = mode == MAP_CAPTURE || mode == MAP_ANNIHILATE;
			CHECK_EQ(m.versusPoints.size(), versus ? (mode == MAP_CAPTURE ? 5u : 2u) : 0u);
			if (versus) {
				CHECK(Reachable(m, m.spawn2));
				for (const GeneratedMap::VersusPoint& p : m.versusPoints)
					CHECK(Reachable(m, p.at));
				CHECK_EQ(m.objectives.size(), 2u);
				CHECK_EQ(m.objectives[0].team, 0);
				CHECK_EQ(m.objectives[1].team, 1);
				// mirrored: the same ground under each base and drop zone
				CHECK_EQ(m.spawn2.r, kCellSide - 1 - m.spawn.r);
				CHECK_EQ(CellHeight(m, m.spawn), CellHeight(m, m.spawn2));
				CHECK_EQ(m.units.size() % 2, 0u);
			}
			for (const Unit& u : m.units) {
				CHECK(Reachable(m, u.cell));
				CHECK(u.tier >= 1 && u.tier <= kPlayerSlots);
				if (u.trigger >= 0)
					CHECK(u.trigger < (int)m.objectives.size());
			}
			int tier1 = 0;
			for (const Unit& u : m.units)
				tier1 += u.tier == 1 ? 1 : 0;
			CHECK(tier1 >= 2);
		}
	}
	fprintf(stderr, "%d maps, %d retries\n", 100 * NUM_MAP_MODES, retries);
}

// G7: the same spec gives the same bytes; another seed, another map
TEST(deterministic)
{
	GeneratedMap a, b, c;
	CHECK(Generate(Spec(12345, 4, MAP_ASSAULT), a));
	CHECK(Generate(Spec(12345, 4, MAP_ASSAULT), b));
	CHECK(Generate(Spec(12346, 4, MAP_ASSAULT), c));
	CHECK(PakFile(a) == PakFile(b));
	CHECK(FitFile(a) == FitFile(b));
	CHECK(ColorMapTga(a) == ColorMapTga(b));
	CHECK(memcmp(a.guid, b.guid, 16) == 0);
	CHECK(memcmp(a.guid, c.guid, 16) != 0);
	CHECK(ContentHash(a) != ContentHash(c));
}

TEST(files_are_well_formed)
{
	GeneratedMap m;
	CHECK(Generate(Spec(77, 2, MAP_DEFENSE), m));
	const std::vector<uint8_t> pak = PakFile(m);
	uint32_t version, first;
	memcpy(&version, pak.data(), 4);
	memcpy(&first, pak.data() + 4, 4);
	CHECK_EQ(version, 0xFEEDFACEu);
	CHECK_EQ(first, 32u);	// six packets
	// the last packet is the GUID
	CHECK(memcmp(pak.data() + pak.size() - 16, m.guid, 16) == 0);
	const std::string fit = FitFile(m);
	CHECK(fit.compare(0, 6, "FITini") == 0);
	CHECK(fit.find("FITend") != std::string::npos);
	CHECK(fit.find("b GeneratedMap = TRUE") != std::string::npos);
	CHECK(fit.find("st GameMode = \"coop\"") != std::string::npos);
	CHECK(fit.find("FailureConditionSpeciesString") != std::string::npos);
	CHECK(fit.find("CoopWave") != std::string::npos);
	for (unsigned char ch : fit)
		CHECK(ch < 128);
	const std::vector<uint8_t> tga = ColorMapTga(m);
	CHECK_EQ(tga.size(), (size_t)(18 + kColorMapSide * kColorMapSide * 3));
	const std::vector<uint8_t> pass = PassabilityFile(m);
	CHECK_EQ(pass.size(), (size_t)(12 + kCellSide * kCellSide));
}

// A fixed seed's map: changes only when the generator is changed on purpose
TEST(golden)
{
	struct G { uint32_t seed; int difficulty, mode; uint32_t hash; };
	static const G kGolden[] = {
		{1, 1, MAP_ASSAULT, 0x6b7176abu},
		{42, 5, MAP_ASSAULT, 0x88611606u},
		{7, 3, MAP_DEFENSE, 0xcc5331efu},
	};
	for (const G& g : kGolden) {
		GeneratedMap m;
		CHECK(Generate(Spec(g.seed, g.difficulty, g.mode), m));
		const uint32_t h = ContentHash(m);
		if (h != g.hash)
			fprintf(stderr, "golden %u/%d/%d: 0x%08xu\n", g.seed, g.difficulty, g.mode, h);
		CHECK_EQ(h, g.hash);
	}
}

TEST(roguelike_defense_waves)
{
	// M6 R8: waves sent by flags, protected buildings and allied trucks
	CHECK_EQ(RogueDefenseWaves(1), 3);
	CHECK_EQ(RogueDefenseWaves(4), 5);
	CHECK_EQ(RogueDefenseWaves(20), 7);
	MapSpec s = Spec(0x51, 6, MAP_DEFENSE);
	s.rogue = true;
	GeneratedMap m;
	CHECK(Generate(s, m));
	CHECK_EQ(m.waveObjectives.size(), (size_t)RogueDefenseWaves(6));
	CHECK_EQ(m.clearedObjectives.size(), m.waveObjectives.size());
	CHECK_EQ(m.protect.size(), (size_t)3);
	int allies = 0;
	for (const Unit& u : m.units)
		allies += u.ally;
	CHECK_EQ(allies, 2);
	// every wave has units for one player, from two directions at this level
	for (int obj : m.waveObjectives) {
		int units = 0;
		for (const Unit& u : m.units)
			units += u.trigger == obj && u.tier == 1;
		CHECK(units > 0);
	}
	const std::string fit = FitFile(m);
	CHECK(fit.find("l WaveCount = 6") != std::string::npos);
	CHECK(fit.find("l ProtectNeeded = 3") != std::string::npos);
	CHECK(fit.find("FlagID = \"protect_lost\"") != std::string::npos);
	CHECK(fit.find("FlagID = \"waves_done\"") != std::string::npos);
	CHECK(fit.find("st GameMode = \"rogue_defense\"") != std::string::npos);
	// the plain defense map keeps its clock
	GeneratedMap plain;
	CHECK(Generate(Spec(0x51, 6, MAP_DEFENSE), plain));
	CHECK(plain.waveObjectives.empty());
	CHECK(FitFile(plain).find("WaveCount") == std::string::npos);
}

TEST(roguelike_shops)
{
	// M6 R3: a level's shop is fixed by its name; rarer 'Mechs come later
	MapSpec early = Spec(0x77, 1, MAP_ASSAULT), late = Spec(0x77, 12, MAP_ASSAULT);
	early.rogue = late.rogue = true;
	const std::vector<std::string> a = ShopMechs(early);
	CHECK_EQ(a.size(), (size_t)kShopSize);
	CHECK(a == ShopMechs(early));
	CHECK_EQ(ShopWeight(2, 1), 0);
	CHECK_EQ(ShopWeight(3, 5), 0);
	CHECK(ShopWeight(3, 12) > 0);
	int rareEarly = 0, rareLate = 0;
	for (uint32_t seed = 1; seed <= 200; seed++) {
		early.seed = late.seed = seed;
		for (const std::string& m : ShopMechs(early))
			rareEarly += m == "Atlas" || m == "Madcat" || m == "Highlander" || m == "Thor";
		const std::vector<std::string> l = ShopMechs(late);
		for (size_t i = 0; i < l.size(); i++) {
			rareLate += l[i] == "Atlas" || l[i] == "Madcat" || l[i] == "Highlander" || l[i] == "Thor";
			for (size_t j = 0; j < i; j++)
				CHECK(l[i] != l[j]);
		}
	}
	CHECK_EQ(rareEarly, 0);
	CHECK(rareLate > 20);
	GeneratedMap map;
	early.seed = 0x77;
	CHECK(Generate(early, map, nullptr));
	CHECK(FitFile(map).find("PurchaseFile = \"" + ShopName(map) + "\"") != std::string::npos);
	CHECK(ShopFile(map).find("st Mech0 = ") != std::string::npos);
}
