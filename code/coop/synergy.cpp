// SPDX-License-Identifier: GPL-3.0-only
// See synergy.h.
#include "synergy.h"

#include <cctype>
#include <cstring>

namespace coop {

namespace {

const char* const kNames[TAG_COUNT] = {"assault", "sniper", "scout", "heavy", "missile", "energy", "command"};

// The stat each tag improves and how much per step (2 / 3 / 4 'Mechs).
struct Bonus {
	Stat	stat;
	float	step[kSynergySteps];
};
const Bonus kBonus[TAG_COUNT] = {
	{STAT_DAMAGE_DEALT, {1.08f, 1.15f, 1.25f}},
	{STAT_RANGE, {1.10f, 1.18f, 1.25f}},
	{STAT_ACCURACY, {1.05f, 1.08f, 1.12f}},
	{STAT_DAMAGE_TAKEN, {0.92f, 0.85f, 0.78f}},
	{STAT_AMMO, {0.90f, 0.82f, 0.75f}},
	{STAT_HEAT, {0.90f, 0.82f, 0.75f}},
	{STAT_ACCURACY, {1.04f, 1.07f, 1.10f}},
};

std::string Lower(std::string s)
{
	for (char& c : s)
		c = (char)tolower((unsigned char)c);
	return s;
}

std::string Trim(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && isspace((unsigned char)s[a]))
		a++;
	while (b > a && isspace((unsigned char)s[b - 1]))
		b--;
	return s.substr(a, b - a);
}

} // namespace

SynergyTag SynergyTagFromName(const std::string& name)
{
	const std::string n = Lower(Trim(name));
	for (int i = 0; i < TAG_COUNT; i++)
		if (n == kNames[i])
			return (SynergyTag)i;
	return TAG_COUNT;
}

const char* SynergyTagName(SynergyTag tag)
{
	return tag >= 0 && tag < TAG_COUNT ? kNames[tag] : "";
}

SynergyTable ParseSynergyCsv(const char* text, size_t len)
{
	SynergyTable table;
	size_t i = 0;
	while (text && i < len) {
		size_t end = i;
		while (end < len && text[end] != '\n')
			end++;
		std::string line(text + i, end - i);
		i = end + 1;
		const size_t hash = line.find('#');
		if (hash != std::string::npos)
			line.resize(hash);
		std::vector<std::string> cells;
		size_t start = 0;
		for (size_t k = 0; k <= line.size(); k++)
			if (k == line.size() || line[k] == ',') {
				cells.push_back(Trim(line.substr(start, k - start)));
				start = k + 1;
			}
		if (cells.size() < 2 || cells[0].empty())
			continue;
		unsigned bits = 0;
		for (size_t c = 1; c < cells.size(); c++) {
			const SynergyTag t = SynergyTagFromName(cells[c]);
			if (t != TAG_COUNT)
				bits |= 1u << t;
		}
		if (bits)
			table[Lower(cells[0])] = bits;
	}
	return table;
}

unsigned SynergyTagsOf(const SynergyTable& table, const char* chassis)
{
	if (!chassis)
		return 0;
	const std::string name = Lower(chassis);
	unsigned bits = 0;
	size_t best = 0;
	for (const auto& e : table)
		if (e.first.size() > best && name.compare(0, e.first.size(), e.first) == 0) {
			best = e.first.size();
			bits = e.second;
		}
	return bits;
}

int SynergyStep(int mechs)
{
	return mechs >= 4 ? 3 : mechs >= 2 ? mechs - 1 : 0;
}

Modifiers SynergyBonus(const int counts[TAG_COUNT])
{
	Modifiers m;
	for (int t = 0; t < TAG_COUNT; t++) {
		const int step = SynergyStep(counts[t]);
		if (step)
			m.value[kBonus[t].stat] *= kBonus[t].step[step - 1];
	}
	return m;
}

} // namespace coop
