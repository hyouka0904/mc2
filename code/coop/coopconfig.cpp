// SPDX-License-Identifier: GPL-3.0-only
#include "coopconfig.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

namespace coop {

static const char* const kModeNames[MODE_COUNT] = {
	"classic", "coop", "rogue_assault", "rogue_defense", "versus"
};

static void CopyId(char* dst, size_t size, const char* src)
{
	std::strncpy(dst, src, size - 1);
	dst[size - 1] = 0;
}

void CoopConfigDefaults(CoopConfig& cfg)
{
	std::memset(&cfg, 0, sizeof(cfg));
	for (int m = 0; m < MODE_COUNT; ++m) {
		ModeConfig& c = cfg.modes[m];
		CopyId(c.id, sizeof(c.id), kModeNames[m]);
		c.minPlayers = 1;
		c.maxPlayers = kMaxPlayers;
		c.baseBudget = 1500000;
		c.dropTonnage = 300;
		c.unlimitedAmmo = false;
		c.repairTruck = true;
		c.callSupplyCooldown = 90.0f;
		CopyId(c.shopPool, sizeof(c.shopPool), "default");
	}
	// the classic game keeps its own rules; these values are never used
	cfg.modes[MODE_CLASSIC].minPlayers = 2;
	cfg.modes[MODE_CLASSIC].unlimitedAmmo = true;
	cfg.modes[MODE_VERSUS].minPlayers = 2;
	cfg.modes[MODE_VERSUS].maxPlayers = 2;
	static const int pct[kMaxPlayers + 1] = {100, 100, 60, 45, 35, 30, 26, 23, 20};
	for (int i = 0; i <= kMaxPlayers; ++i)
		cfg.budgetPercent[i] = pct[i];
}

GameMode ModeFromName(const char* name)
{
	if (!name)
		return MODE_CLASSIC;
	for (int m = 0; m < MODE_COUNT; ++m)
		if (!std::strcmp(name, kModeNames[m]))
			return (GameMode)m;
	return MODE_CLASSIC;
}

const char* ModeName(GameMode mode)
{
	return mode < MODE_COUNT ? kModeNames[mode] : kModeNames[MODE_CLASSIC];
}

static std::string Trim(const std::string& s)
{
	size_t b = 0, e = s.size();
	while (b < e && std::isspace((unsigned char)s[b]))
		++b;
	while (e > b && std::isspace((unsigned char)s[e - 1]))
		--e;
	return s.substr(b, e - b);
}

// Splits the text into lines without '\r' and without // comments outside quotes.
template <class F>
static void ForEachLine(const char* text, size_t len, F f)
{
	size_t i = 0;
	while (i < len) {
		size_t e = i;
		while (e < len && text[e] != '\n')
			++e;
		std::string line(text + i, e - i);
		bool quoted = false;
		for (size_t k = 0; k < line.size(); ++k) {
			if (line[k] == '"')
				quoted = !quoted;
			else if (!quoted && line[k] == '/' && k + 1 < line.size() && line[k + 1] == '/') {
				line.resize(k);
				break;
			}
		}
		f(Trim(line));
		i = e + 1;
	}
}

static bool ParseBool(const std::string& v)
{
	return v == "TRUE" || v == "true" || v == "1";
}

static void SetKey(ModeConfig& c, const std::string& key, std::string value)
{
	if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
		value = value.substr(1, value.size() - 2);
	const long n = std::strtol(value.c_str(), nullptr, 10);
	if (key == "MinPlayers")
		c.minPlayers = (int)n;
	else if (key == "MaxPlayers")
		c.maxPlayers = (int)n;
	else if (key == "BaseBudget")
		c.baseBudget = (int)n;
	else if (key == "DropTonnage")
		c.dropTonnage = (int)n;
	else if (key == "UnlimitedAmmo")
		c.unlimitedAmmo = ParseBool(value);
	else if (key == "SupplyDepots")
		c.supplyDepots = ParseBool(value);
	else if (key == "Airdrops")
		c.airdrops = ParseBool(value);
	else if (key == "RepairTruck")
		c.repairTruck = ParseBool(value);
	else if (key == "CallSupply")
		c.callSupply = ParseBool(value);
	else if (key == "SalvageAmmo")
		c.salvageAmmo = ParseBool(value);
	else if (key == "CallSupplyCooldown")
		c.callSupplyCooldown = (float)std::strtod(value.c_str(), nullptr);
	else if (key == "ShopPool")
		CopyId(c.shopPool, sizeof(c.shopPool), value.c_str());
}

static void Clamp(ModeConfig& c)
{
	if (c.maxPlayers < 1)
		c.maxPlayers = 1;
	if (c.maxPlayers > kMaxPlayers)
		c.maxPlayers = kMaxPlayers;
	if (c.minPlayers < 1)
		c.minPlayers = 1;
	if (c.minPlayers > c.maxPlayers)
		c.minPlayers = c.maxPlayers;
	if (c.baseBudget < 0)
		c.baseBudget = 0;
	if (c.dropTonnage < 0)
		c.dropTonnage = 0;
	if (c.callSupplyCooldown < 0.0f)
		c.callSupplyCooldown = 0.0f;
}

bool ParseCoopModes(const char* text, size_t len, CoopConfig& cfg)
{
	if (!text || len < 6 || std::strncmp(text, "FITini", 6) != 0)
		return false;
	ModeConfig* cur = nullptr;
	ForEachLine(text, len, [&](const std::string& line) {
		if (line.empty() || line == "FITini" || line == "FITend")
			return;
		if (line.front() == '[') {
			const size_t close = line.find(']');
			const std::string name = Trim(line.substr(1, close == std::string::npos ? std::string::npos : close - 1));
			const GameMode m = ModeFromName(name.c_str());
			// the classic game is never configured from here
			cur = (m != MODE_CLASSIC) ? &cfg.modes[m] : nullptr;
			return;
		}
		const size_t eq = line.find('=');
		if (!cur || eq == std::string::npos)
			return;
		std::string left = Trim(line.substr(0, eq));
		const size_t sp = left.find_last_of(" \t");	// "<type> key"
		const std::string key = sp == std::string::npos ? left : left.substr(sp + 1);
		SetKey(*cur, key, Trim(line.substr(eq + 1)));
	});
	for (int m = 0; m < MODE_COUNT; ++m)
		Clamp(cfg.modes[m]);
	return true;
}

bool ParseBudget(const char* text, size_t len, CoopConfig& cfg)
{
	if (!text)
		return false;
	ForEachLine(text, len, [&](std::string line) {
		const size_t hash = line.find('#');
		if (hash != std::string::npos)
			line = Trim(line.substr(0, hash));
		const size_t comma = line.find(',');
		if (line.empty() || comma == std::string::npos || !std::isdigit((unsigned char)line[0]))
			return;
		const long players = std::strtol(line.c_str(), nullptr, 10);
		const long pct = std::strtol(line.c_str() + comma + 1, nullptr, 10);
		if (players >= 1 && players <= kMaxPlayers && pct >= 0 && pct <= 1000)
			cfg.budgetPercent[players] = (int)pct;
	});
	return true;
}

int PlayerBudget(const CoopConfig& cfg, GameMode mode, int players)
{
	if (mode >= MODE_COUNT)
		mode = MODE_CLASSIC;
	if (players < 1)
		players = 1;
	if (players > kMaxPlayers)
		players = kMaxPlayers;
	return (int)((long long)cfg.modes[mode].baseBudget * cfg.budgetPercent[players] / 100);
}

} // namespace coop
