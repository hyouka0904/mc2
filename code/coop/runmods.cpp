// SPDX-License-Identifier: GPL-3.0-only
// See runmods.h.
#include "runmods.h"

#include <cctype>
#include <cstdlib>
#include <cstring>

namespace coop {

namespace {

const char* const kStatNames[STAT_COUNT] = {"damage_dealt", "damage_taken", "accuracy", "range",
											"speed", "armor", "heat", "ammo"};
const char* const kTierNames[MOD_TIER_COUNT] = {"green", "yellow", "red"};

std::string Trim(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && isspace((unsigned char)s[a]))
		a++;
	while (b > a && isspace((unsigned char)s[b - 1]))
		b--;
	std::string t = s.substr(a, b - a);
	for (char& c : t)
		c = (char)tolower((unsigned char)c);
	return t;
}

std::vector<std::string> Split(const std::string& s, char sep)
{
	std::vector<std::string> out;
	size_t start = 0;
	for (;;) {
		const size_t at = s.find(sep, start);
		out.push_back(Trim(s.substr(start, at == std::string::npos ? std::string::npos : at - start)));
		if (at == std::string::npos)
			return out;
		start = at + 1;
	}
}

// the same small hash as run.cpp's offers (fixed on every platform)
uint32_t Mix(uint32_t a, uint32_t b)
{
	uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2));
	h ^= h >> 16;
	h *= 0x85ebca6bu;
	h ^= h >> 13;
	h *= 0xc2b2ae35u;
	h ^= h >> 16;
	return h;
}

} // namespace

int RunModNameString(int index)
{
	const int kFirst = 60351;		// IDS_RUNMOD_0 .. IDS_RUNMOD_10
	const int kSecond = 60396;		// IDS_RUNMOD_11 ..
	if (index < 0 || index >= kMaxRunMods)
		return 0;
	return index < 11 ? kFirst + index : kSecond + index - 11;
}

const char* RunModStatName(Stat s)
{
	return s >= 0 && s < STAT_COUNT ? kStatNames[s] : "";
}

RunModTable ParseRunModsCsv(const char* text, size_t len)
{
	RunModTable table;
	if (!text)
		return table;
	size_t start = 0;
	while (start < len && (int)table.size() < kMaxRunMods) {
		size_t end = start;
		while (end < len && text[end] != '\n')
			end++;
		const std::string line(text + start, end - start);
		start = end + 1;
		const std::string t = Trim(line);
		if (t.empty() || t[0] == '#')
			continue;
		const std::vector<std::string> f = Split(t, ',');
		if (f.size() < 5 || f[0].empty())
			continue;
		RunMod m;
		m.id = f[0];
		m.tier = -1;
		for (int i = 0; i < MOD_TIER_COUNT; i++)
			if (f[1] == kTierNames[i])
				m.tier = i;
		m.unlockCost = atoi(f[2].c_str());
		m.installCost = atoi(f[3].c_str());
		bool ok = m.tier >= 0 && m.unlockCost >= 0 && m.installCost >= 0;
		for (const std::string& e : Split(f[4], ';')) {
			const size_t eq = e.find('=');
			if (eq != std::string::npos) {
				const std::string key = Trim(e.substr(0, eq)), value = e.substr(eq + 1);
				const size_t colon = value.find(':');
				const float a = (float)atof(value.c_str());
				const float b = colon == std::string::npos ? 0.0f : (float)atof(value.c_str() + colon + 1);
				bool special = true;
				if (key == "class") {
					m.weaponClass = WEAPON_OTHER;
					for (int c = 0; c < WEAPON_CLASS_COUNT; c++)
						if (value == WeaponClassName(c))
							m.weaponClass = c;
					ok = ok && m.weaponClass != WEAPON_OTHER;
				}
				else if (key == "splash") {
					m.hit.splash = a;
					m.hit.splashRadius = b;
					ok = ok && a > 0.0f && a <= 1.0f && b > 0.0f;
				}
				else if (key == "mark") {
					m.hit.mark = a;
					m.hit.markSeconds = b;
					ok = ok && a > 0.0f && b > 0.0f;
				}
				else if (key == "burn") {
					m.hit.burn = a;
					m.hit.burnSeconds = b;
					ok = ok && a > 0.0f && b > 0.0f;
				}
				else if (key == "ion") {
					m.hit.ion = a;
					ok = ok && a > 0.0f;
				}
				else if (key == "selfjam") {
					m.hit.selfJam = a;
					m.hit.selfJamSeconds = b;
					ok = ok && a > 0.0f && a <= 1.0f && b > 0.0f;
				}
				else
					special = false;
				if (special)
					continue;
			}
			int stat = -1;
			for (int s = 0; s < STAT_COUNT && eq != std::string::npos; s++)
				if (Trim(e.substr(0, eq)) == kStatNames[s])
					stat = s;
			const float v = eq == std::string::npos ? 0.0f : (float)atof(e.c_str() + eq + 1);
			if (stat < 0 || v <= 0.0f)
				ok = false;
			else
				m.effect.value[stat] = v;
		}
		// hit effects belong to a weapon class
		if (m.hit.Any() && m.weaponClass == WEAPON_OTHER)
			ok = false;
		if (ok)
			table.push_back(m);
	}
	return table;
}

void RunModOffers(const RunModTable& table, uint32_t seed, int level, int out[3])
{
	out[0] = out[1] = out[2] = -1;
	const int n = (int)table.size();
	// tier weights: green / yellow / red, red only from level 3 on
	const int w[MOD_TIER_COUNT] = {level < 4 ? 60 : 40, level < 4 ? 30 : 40, level < 3 ? 0 : (level < 6 ? 10 : 20)};
	for (int i = 0; i < 3 && i < n; i++) {
		for (int tries = 0; tries < 64 && out[i] < 0; tries++) {
			const uint32_t h = Mix(seed ^ 0x0dd5u, (uint32_t)(level * 512 + i * 64 + tries));
			int total = 0;
			for (int k = 0; k < n; k++)
				total += w[table[k].tier];
			if (total <= 0)
				break;
			int r = (int)(h % (uint32_t)total), pick = -1;
			for (int k = 0; k < n && pick < 0; k++) {
				r -= w[table[k].tier];
				if (r < 0)
					pick = k;
			}
			bool taken = false;
			for (int j = 0; j < i; j++)
				taken |= out[j] == pick;
			if (!taken)
				out[i] = pick;
		}
	}
}

int RunModAvailable(const RunPlayer& p, int money)
{
	return money - p.modSpent;
}

bool RunModUnlock(RunPlayer& p, const RunModTable& table, int mod, int money)
{
	if (mod < 0 || mod >= (int)table.size() || mod >= kMaxRunMods || (p.unlocked >> mod & 1))
		return false;
	if (RunModAvailable(p, money) < table[mod].unlockCost)
		return false;
	p.unlocked |= 1u << mod;
	p.modSpent += table[mod].unlockCost;
	return true;
}

bool RunModInstall(RunPlayer& p, const RunModTable& table, int slot, int mod, int money)
{
	if (slot < 0 || slot >= kRunSlots)
		return false;
	if (mod < 0) {
		p.installs[slot] = 0;
		return true;
	}
	if (mod >= (int)table.size() || mod >= kMaxRunMods || !(p.unlocked >> mod & 1) || p.installs[slot] == mod + 1)
		return false;
	if (RunModAvailable(p, money) < table[mod].installCost)
		return false;
	p.installs[slot] = (uint8_t)(mod + 1);
	p.modSpent += table[mod].installCost;
	return true;
}

} // namespace coop
