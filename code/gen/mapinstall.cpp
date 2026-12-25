// SPDX-License-Identifier: GPL-3.0-only
// The game's side of the map generator: see mapinstall.h.
#include "gen/mapinstall.h"
#include "gen/mapgen.h"

#include "gameos.hpp"
#include "gos_mods.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace gen {

namespace {

std::mutex g_lock;
std::map<std::string, std::string> g_files;	// game path -> file made this run
std::set<std::string> g_failed;

bool WriteBytes(const std::filesystem::path& path, const void* data, size_t size, std::string* error)
{
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	FILE* f = fopen(path.string().c_str(), "wb");
	if (!f || fwrite(data, 1, size, f) != size) {
		if (f)
			fclose(f);
		if (error)
			*error = "cannot write " + path.string();
		return false;
	}
	return fclose(f) == 0;
}

std::string GuidText(const uint8_t guid[16])
{
	char buf[40];
	for (int i = 0; i < 16; i++)
		snprintf(buf + 2 * i, 3, "%02x", guid[i]);
	return buf;
}

// "shop.fit" 0, "shop1f.fit" 0x1f (R3: a player's own shop), else -1
int ShopSalt(const std::string& suffix)
{
	if (suffix == "shop.fit")
		return 0;
	if (suffix.size() != 10 || suffix.compare(0, 4, "shop") != 0 || suffix.compare(6, 4, ".fit") != 0)
		return -1;
	int salt = 0;
	for (int i = 4; i < 6; i++) {
		const char ch = suffix[i];
		const int v = (ch >= '0' && ch <= '9') ? ch - '0' : ((ch >= 'a' && ch <= 'f') ? ch - 'a' + 10 : -1);
		if (v < 0)
			return -1;
		salt = salt * 16 + v;
	}
	return salt > 0 ? salt : -1;
}

// Splits "data/missions/gen1_a0000002a_03.fit" into the map name and what
// the game wants; false for any other file.
bool Wanted(const std::string& path, std::string& name, std::string& suffix)
{
	static const char* const kDirs[] = {"data/missions/", "data/textures/"};
	for (int d = 0; d < 2; d++) {
		const size_t n = strlen(kDirs[d]);
		if (path.compare(0, n, kDirs[d]) != 0 || path.size() < n + 17)
			continue;
		name = path.substr(n, 17);
		suffix = path.substr(n + 17);
		MapSpec spec;
		if (!ParseMapName(name.c_str(), spec))
			return false;
		if (d == 0)
			return suffix == ".fit" || suffix == ".pak" || suffix == ".pass" || (spec.rogue && ShopSalt(suffix) >= 0);
		return suffix == ".burnin.tga";
	}
	return false;
}

const char* Provide(const char* gamePath)
{
	if (!gamePath || !strstr(gamePath, "gen1_"))
		return nullptr;
	std::string name, suffix;
	const std::string path = gamePath;
	if (!Wanted(path, name, suffix))
		return nullptr;
	std::lock_guard<std::mutex> lock(g_lock);
	auto it = g_files.find(path);
	if (it != g_files.end())
		return it->second.c_str();
	if (g_failed.count(name))
		return nullptr;
	char user[1024];
	MapSpec spec;
	// R3: a player's own shop needs only the map's name
	const int salt = ShopSalt(suffix);
	if (salt > 0) {
		GeneratedMap shopOf;
		std::string error;
		if (!gos_GetUserDataDirectory(user, sizeof(user)) || !ParseMapName(name.c_str(), shopOf.spec))
			return nullptr;
		shopOf.name = name;
		const std::string file = std::string(user) + "/generated/data/missions/" + ShopName(name, salt) + ".fit";
		const std::string text = ShopFile(shopOf, salt);
		if (!WriteBytes(file, text.data(), text.size(), &error)) {
			fprintf(stderr, "[gen] cannot make the shop %s: %s\n", path.c_str(), error.c_str());
			return nullptr;
		}
		g_files[path] = file;
		return g_files[path].c_str();
	}
	GeneratedMap map;
	std::string error;
	if (!gos_GetUserDataDirectory(user, sizeof(user)) || !ParseMapName(name.c_str(), spec) || !Generate(spec, map, &error)
		|| !WriteGeneratedMap(map, std::string(user) + "/generated", &error)) {
		fprintf(stderr, "[gen] cannot make %s: %s\n", name.c_str(), error.c_str());
		g_failed.insert(name);
		return nullptr;
	}
	const std::string root = std::string(user) + "/generated/data/";
	g_files["data/missions/" + name + ".fit"] = root + "missions/" + name + ".fit";
	g_files["data/missions/" + name + ".pak"] = root + "missions/" + name + ".pak";
	g_files["data/missions/" + name + ".pass"] = root + "missions/" + name + ".pass";
	g_files["data/textures/" + name + ".burnin.tga"] = root + "textures/" + name + ".burnin.tga";
	if (spec.rogue)
		g_files["data/missions/" + ShopName(map) + ".fit"] = root + "missions/" + ShopName(map) + ".fit";
	fprintf(stderr, "[gen] made %s: landform %d, %d tries, %d buildings, %d enemy units, %d objectives, guid %s\n",
			name.c_str(), map.templ, map.attempts, (int)map.buildings.size(), (int)map.units.size(),
			(int)map.objectives.size(), GuidText(map.guid).c_str());
	it = g_files.find(path);
	return it == g_files.end() ? nullptr : it->second.c_str();
}

// A top view: the colours, the bases (red), buildings (dark red), enemy
// units (orange, elite yellow), the drop zone (green) and the extraction (blue).
std::vector<uint8_t> Preview(const GeneratedMap& map)
{
	const int side = 512;
	std::vector<uint8_t> tga = ColorMapTga(map);	// 1536 square, 24 bits, top-left origin
	std::vector<uint8_t> px((size_t)side * side * 3);
	const int src = kColorMapSide, k = src / side;
	for (int y = 0; y < side; y++)
		for (int x = 0; x < side; x++) {
			int sum[3] = {0, 0, 0};
			for (int dy = 0; dy < k; dy++)
				for (int dx = 0; dx < k; dx++) {
					const size_t i = 18 + ((size_t)(y * k + dy) * src + (x * k + dx)) * 3;
					for (int c = 0; c < 3; c++)
						sum[c] += tga[i + c];
				}
			for (int c = 0; c < 3; c++)
				px[((size_t)y * side + x) * 3 + c] = (uint8_t)(sum[c] / (k * k));
		}
	auto dot = [&](const Point& p, int radius, uint8_t r, uint8_t g, uint8_t b) {
		const int cx = p.c * side / kCellSide, cy = p.r * side / kCellSide;
		for (int y = cy - radius; y <= cy + radius; y++)
			for (int x = cx - radius; x <= cx + radius; x++)
				if (x >= 0 && y >= 0 && x < side && y < side) {
					uint8_t* q = &px[((size_t)y * side + x) * 3];
					q[0] = b;	// TGA keeps blue first
					q[1] = g;
					q[2] = r;
				}
	};
	for (const Point& s : map.sites)
		dot(s, 6, 200, 30, 30);
	for (const Building& b : map.buildings)
		dot(b.cell, 3, b.team == kEnemyTeam ? 120 : 40, 20, b.team == kEnemyTeam ? 20 : 160);
	for (const Unit& u : map.units)
		dot(u.cell, 2, u.ally ? 40 : (u.wreck ? 150 : 255), u.ally ? 200 : (u.wreck ? 150 : (u.elite ? 230 : 140)), u.ally ? 255 : (u.wreck ? 150 : 0));
	dot(map.spawn, 6, 40, 220, 60);
	if (map.spec.mode == MAP_CAPTURE || map.spec.mode == MAP_ANNIHILATE)
		dot(map.spawn2, 6, 230, 160, 40);
	for (const GeneratedMap::VersusPoint& p : map.versusPoints)
		dot(p.at, 4, 255, 255, 255);
	if (map.spec.mode == MAP_ASSAULT)
		dot(map.extract, 6, 40, 90, 230);
	std::vector<uint8_t> out(tga.begin(), tga.begin() + 18);
	out[12] = out[14] = (uint8_t)(side & 255);
	out[13] = out[15] = (uint8_t)(side >> 8);
	out.insert(out.end(), px.begin(), px.end());
	return out;
}

} // namespace

void InstallMapFileProvider()
{
	gos_SetGeneratedFileProvider(Provide);
}

bool WriteGeneratedMap(const GeneratedMap& map, const std::string& root, std::string* error)
{
	const std::filesystem::path missions = std::filesystem::path(root) / "data" / "missions";
	const std::filesystem::path textures = std::filesystem::path(root) / "data" / "textures";
	const std::vector<uint8_t> pak = PakFile(map), pass = PassabilityFile(map), tga = ColorMapTga(map);
	const std::string fit = FitFile(map);
	if (map.spec.rogue) {
		const std::string shop = ShopFile(map);
		if (!WriteBytes(missions / (ShopName(map) + ".fit"), shop.data(), shop.size(), error))
			return false;
	}
	return WriteBytes(missions / (map.name + ".pak"), pak.data(), pak.size(), error)
		&& WriteBytes(missions / (map.name + ".fit"), fit.data(), fit.size(), error)
		&& WriteBytes(missions / (map.name + ".pass"), pass.data(), pass.size(), error)
		&& WriteBytes(textures / (map.name + ".burnin.tga"), tga.data(), tga.size(), error);
}

int RunGenMapCommand(const char* seed, const char* difficulty, const char* mode, const char* dir)
{
	MapSpec spec;
	char* end = nullptr;
	spec.seed = (uint32_t)strtoul(seed ? seed : "", &end, 0);
	const bool seedOk = seed && *seed && end && !*end;
	spec.difficulty = difficulty ? atoi(difficulty) : 0;
	static const char* const kModes[NUM_MAP_MODES] = {"assault", "defense", "escort", "salvage", "recon", "capture", "annihilate"};
	spec.mode = -1;
	for (int i = 0; i < NUM_MAP_MODES; i++)
		if (mode && !strcmp(mode, kModes[i]))
			spec.mode = i;
	if (!seedOk || spec.difficulty < 1 || spec.difficulty > 99 || spec.mode < 0 || !dir || !*dir) {
		fprintf(stderr, "usage: mc2 -genmap <seed> <difficulty 1-99> <assault|defense|escort|salvage|recon|capture|annihilate> <output folder>\n");
		return 2;
	}
	GeneratedMap map;
	std::string error;
	if (!Generate(spec, map, &error) || !WriteGeneratedMap(map, dir, &error)) {
		fprintf(stderr, "[gen] %s: %s\n", MapName(spec).c_str(), error.c_str());
		return 1;
	}
	const std::vector<uint8_t> preview = Preview(map);
	if (!WriteBytes(std::filesystem::path(dir) / (map.name + ".preview.tga"), preview.data(), preview.size(), &error)) {
		fprintf(stderr, "[gen] %s\n", error.c_str());
		return 1;
	}
	int tiers[kPlayerSlots] = {};
	for (const Unit& u : map.units)
		for (int t = u.tier; t <= kPlayerSlots; t++)
			tiers[t - 1]++;
	printf("%s: landform %d, %d tries, %d of %d cells reachable, %d bases, %d buildings, "
		   "enemy units for 1-4 players %d/%d/%d/%d, %d objectives, content %08x, guid %s\n",
		   map.name.c_str(), map.templ, map.attempts, map.reachableCells, kCellSide * kCellSide,
		   (int)map.sites.size(), (int)map.buildings.size(), tiers[0], tiers[1], tiers[2], tiers[3],
		   (int)map.objectives.size(), ContentHash(map), GuidText(map.guid).c_str());
	return 0;
}

} // namespace gen
