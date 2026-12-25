// SPDX-License-Identifier: GPL-3.0-only
// Two-player versus: capture points and victory bars (code/coop/versus.h, ROADMAP M7).
#include "mc2test.h"
#include "versus.h"

#include <cstdio>
#include <cstring>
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

// two bases (side 0 and 1) and two neutral points
static VersusState Map()
{
	VersusState s;
	s.mode = VERSUS_CAPTURE;
	s.numPoints = 4;
	s.points[0].base = 0;
	s.points[1].base = 1;
	VersusReset(s);
	return s;
}

static void Run(VersusState& s, const VersusRules& r, int point, int units0, int units1, int ms)
{
	int present[kVersusPoints][kVersusSides];
	memset(present, 0, sizeof(present));
	if (point >= 0) {
		present[point][0] = units0;
		present[point][1] = units1;
	}
	for (int t = 0; t < ms; t += 500)
		VersusStep(s, r, present, 500);
}

TEST(rules_file)
{
	const std::string text = ReadSource("data/coop/pvp.fit");
	VersusRules r;
	r.barTarget = 1;
	CHECK(ParseVersusRules(text.data(), text.size(), r));
	CHECK_EQ(r.captureMs, 15000);
	CHECK_EQ(r.drainPercent, 50);
	CHECK_EQ(r.neutralRate, 1);
	CHECK_EQ(r.baseRate, 4);
	CHECK_EQ(r.barTarget, 300);
	CHECK_EQ(r.radius, 400);
	VersusRules d;
	CHECK(!ParseVersusRules("nonsense", 8, d));
}

TEST(own_base_fills_nothing)
{
	VersusRules r;
	VersusState s = Map();
	CHECK_EQ(s.points[0].owner, 0);
	CHECK_EQ(s.points[1].owner, 1);
	CHECK_EQ(s.points[2].owner, -1);
	CHECK_EQ(VersusRate(s, r, 0), 0);
	Run(s, r, 0, 3, 0, 60000);
	CHECK_EQ(s.barMs[0], 0);
	CHECK_EQ(s.barMs[1], 0);
}

TEST(capture_contest_and_drain)
{
	VersusRules r;
	VersusState s = Map();
	Run(s, r, 2, 1, 0, 10000);
	CHECK_EQ(s.points[2].capturer, 0);
	CHECK_EQ(s.points[2].progressMs, 10000);
	Run(s, r, 2, 1, 1, 20000);	// both there: holds
	CHECK_EQ(s.points[2].progressMs, 10000);
	Run(s, r, 2, 0, 0, 4000);	// nobody: drains at half speed
	CHECK_EQ(s.points[2].progressMs, 8000);
	Run(s, r, 2, 0, 2, 3000);	// the other side drains it first
	CHECK_EQ(s.points[2].capturer, 0);
	CHECK_EQ(s.points[2].progressMs, 5000);
	Run(s, r, 2, 0, 2, 5000);
	CHECK_EQ(s.points[2].capturer, 1);
	CHECK_EQ(s.points[2].progressMs, 0);
	Run(s, r, 2, 0, 2, 15000);
	CHECK_EQ(s.points[2].owner, 1);
	CHECK_EQ(s.points[2].capturer, -1);
	CHECK_EQ(VersusRate(s, r, 1), 1);
}

TEST(bar_rates_and_winner)
{
	VersusRules r;
	VersusState s = Map();
	s.points[2].owner = 0;
	s.points[3].owner = 0;
	CHECK_EQ(VersusRate(s, r, 0), 2);
	s.points[1].owner = 0;	// the other side's base
	CHECK_EQ(VersusRate(s, r, 0), 6);
	CHECK_EQ(VersusRate(s, r, 1), 0);
	Run(s, r, -1, 0, 0, 49500);
	CHECK_EQ(s.winner, -1);
	CHECK_EQ(s.barMs[0], 297000);
	Run(s, r, -1, 0, 0, 500);
	CHECK_EQ(s.winner, 0);
	CHECK_EQ(s.barMs[0], 300000);
	Run(s, r, -1, 0, 0, 5000);	// over: nothing moves
	CHECK_EQ(s.barMs[0], 300000);
}

TEST(annihilate_has_no_bars)
{
	VersusRules r;
	VersusState s = Map();
	s.mode = VERSUS_ANNIHILATE;
	s.points[2].owner = 0;
	Run(s, r, 3, 1, 0, 60000);
	CHECK_EQ(s.barMs[0], 0);
	CHECK_EQ(s.points[3].owner, -1);
}

TEST(annihilate_bounty)
{
	VersusRules r;
	const char fit[] = "FITini\n[Annihilate]\nl BountyVehicle = 700\nl BountyMech = 2500\nFITend\n";
	CHECK(ParseVersusRules(fit, sizeof(fit) - 1, r));
	CHECK_EQ(r.bountyVehicle, 700);
	CHECK_EQ(VersusBounty(r, VERSUS_ANNIHILATE, true, true), 2500);
	CHECK_EQ(VersusBounty(r, VERSUS_ANNIHILATE, true, false), 700);
	CHECK_EQ(VersusBounty(r, VERSUS_ANNIHILATE, false, true), 0);	// the other player's units pay nothing
	CHECK_EQ(VersusBounty(r, VERSUS_CAPTURE, true, true), 0);
	// the file's values
	VersusRules f;
	const std::string text = ReadSource("data/coop/pvp.fit");
	CHECK(ParseVersusRules(text.data(), text.size(), f));
	CHECK(f.bountyVehicle > 0 && f.bountyMech > f.bountyVehicle);
}
