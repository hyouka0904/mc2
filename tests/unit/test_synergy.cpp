// SPDX-License-Identifier: GPL-3.0-only
// Roguelike synergy tags (code/coop/synergy.h, ROADMAP M6 R4).
#include "mc2test.h"
#include "synergy.h"

#include <cstdio>
#include <string>

using namespace coop;

static std::string ReadSource(const char* rel)
{
	std::string path = std::string(MC2_SOURCE_DIR) + "/" + rel, text;
	if (FILE* f = std::fopen(path.c_str(), "rb")) {
		char buf[4096];
		size_t n;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			text.append(buf, n);
		std::fclose(f);
	}
	return text;
}

TEST(table_file)
{
	const std::string text = ReadSource("data/coop/synergy.csv");
	const SynergyTable table = ParseSynergyCsv(text.data(), text.size());
	CHECK(table.size() >= 29);
	CHECK_EQ(SynergyTagsOf(table, "Atlas"), (1u << TAG_HEAVY) | (1u << TAG_COMMAND));
	CHECK_EQ(SynergyTagsOf(table, "catapult"), (1u << TAG_MISSILE) | (1u << TAG_SNIPER));
	CHECK_EQ(SynergyTagsOf(table, "RAVEN"), (1u << TAG_SCOUT) | (1u << TAG_MISSILE));
	CHECK_EQ(SynergyTagsOf(table, "Nothing"), 0u);
	for (const auto& e : table)
		CHECK(e.second != 0);
}

TEST(parsing)
{
	const char csv[] = "# a comment\nFoo, assault , HEAVY\nBar,unknown\n\nBaz,sniper # trailing\nFooBar,scout\n";
	const SynergyTable t = ParseSynergyCsv(csv, sizeof(csv) - 1);
	CHECK_EQ(t.size(), (size_t)3);	// Bar has no known tag
	CHECK_EQ(SynergyTagsOf(t, "Foo"), (1u << TAG_ASSAULT) | (1u << TAG_HEAVY));
	CHECK_EQ(SynergyTagsOf(t, "Baz"), 1u << TAG_SNIPER);
	// the longest matching name wins
	CHECK_EQ(SynergyTagsOf(t, "FooBar Prime"), 1u << TAG_SCOUT);
	CHECK_EQ(SynergyTagsOf(t, nullptr), 0u);
	CHECK_EQ((int)SynergyTagFromName("Command"), (int)TAG_COMMAND);
	CHECK_EQ((int)SynergyTagFromName("x"), (int)TAG_COUNT);
}

TEST(steps_and_bonuses)
{
	CHECK_EQ(SynergyStep(0), 0);
	CHECK_EQ(SynergyStep(1), 0);
	CHECK_EQ(SynergyStep(2), 1);
	CHECK_EQ(SynergyStep(3), 2);
	CHECK_EQ(SynergyStep(4), 3);
	CHECK_EQ(SynergyStep(6), 3);
	int counts[TAG_COUNT] = {};
	Modifiers none = SynergyBonus(counts);
	for (int s = 0; s < STAT_COUNT; s++)
		CHECK(none.value[s] == 1.0f);
	counts[TAG_ASSAULT] = 2;
	counts[TAG_HEAVY] = 4;
	counts[TAG_SCOUT] = 3;
	counts[TAG_COMMAND] = 2;
	const Modifiers m = SynergyBonus(counts);
	CHECK(m[STAT_DAMAGE_DEALT] > 1.079f && m[STAT_DAMAGE_DEALT] < 1.081f);
	CHECK(m[STAT_DAMAGE_TAKEN] > 0.779f && m[STAT_DAMAGE_TAKEN] < 0.781f);
	// scout and command both raise the hit chance: they multiply
	CHECK(m[STAT_ACCURACY] > 1.08f * 1.04f - 0.001f && m[STAT_ACCURACY] < 1.08f * 1.04f + 0.001f);
	CHECK(m[STAT_RANGE] == 1.0f);
}
