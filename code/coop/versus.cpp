// SPDX-License-Identifier: GPL-3.0-only
// Two-player versus (ROADMAP M7); see versus.h.

#include "versus.h"
#include "fittext.h"

#include <cstdlib>
#include <cstring>

namespace coop {

bool ParseVersusRules(const char* text, size_t len, VersusRules& rules)
{
	if (!text || len < 6 || strncmp(text, "FITini", 6) != 0)
		return false;
	std::string block;
	ForEachLine(text, len, [&](const std::string& line) {
		const std::string b = BlockName(line);
		if (!b.empty()) {
			block = b;
			return;
		}
		std::string key, value;
		if ((block != "Capture" && block != "Annihilate") || !KeyValue(line, key, value))
			return;
		const double v = atof(value.c_str());
		if (block == "Annihilate") {
			if (key == "BountyVehicle")
				rules.bountyVehicle = (int)v;
			else if (key == "BountyMech")
				rules.bountyMech = (int)v;
			return;
		}
		if (key == "CaptureSeconds")
			rules.captureMs = (int)(v * 1000.0 + 0.5);
		else if (key == "DrainPercent")
			rules.drainPercent = (int)v;
		else if (key == "NeutralRate")
			rules.neutralRate = (int)v;
		else if (key == "EnemyBaseRate")
			rules.baseRate = (int)v;
		else if (key == "BarTarget")
			rules.barTarget = (int)v;
		else if (key == "Radius")
			rules.radius = (int)v;
	});
	if (rules.captureMs < 1000)
		rules.captureMs = 1000;
	if (rules.barTarget < 1)
		rules.barTarget = 1;
	if (rules.drainPercent < 0)
		rules.drainPercent = 0;
	if (rules.bountyVehicle < 0)
		rules.bountyVehicle = 0;
	if (rules.bountyMech < 0)
		rules.bountyMech = 0;
	return true;
}

int VersusBounty(const VersusRules& rules, int mode, bool neutralVictim, bool mech)
{
	if (mode != VERSUS_ANNIHILATE || !neutralVictim)
		return 0;
	return mech ? rules.bountyMech : rules.bountyVehicle;
}

void VersusReset(VersusState& s)
{
	s.barMs[0] = s.barMs[1] = 0;
	s.winner = -1;
	for (int k = 0; k < s.numPoints && k < kVersusPoints; k++) {
		CapturePoint& p = s.points[k];
		p.owner = p.base;
		p.capturer = -1;
		p.progressMs = 0;
	}
}

int VersusRate(const VersusState& s, const VersusRules& r, int side)
{
	int rate = 0;
	bool enemyBase = false;
	for (int k = 0; k < s.numPoints && k < kVersusPoints; k++) {
		const CapturePoint& p = s.points[k];
		if (p.owner != side)
			continue;
		if (p.base < 0)
			rate += r.neutralRate;
		else if (p.base != side)
			enemyBase = true;
	}
	return rate + (enemyBase ? r.baseRate : 0);
}

unsigned VersusStep(VersusState& s, const VersusRules& r, const int present[kVersusPoints][kVersusSides], int dtMs)
{
	unsigned changed = 0;
	if (s.mode != VERSUS_CAPTURE || s.winner >= 0 || dtMs <= 0)
		return 0;
	const int drain = dtMs * r.drainPercent / 100;
	for (int k = 0; k < s.numPoints && k < kVersusPoints; k++) {
		CapturePoint& p = s.points[k];
		const bool a = present[k][0] > 0, b = present[k][1] > 0;
		if (a && b)
			continue;	// contested: the bar holds
		if (!a && !b) {
			p.progressMs -= drain;
			if (p.progressMs <= 0) {
				p.progressMs = 0;
				p.capturer = -1;
			}
			continue;
		}
		const int side = a ? 0 : 1;
		if (p.owner == side) {
			// the owner back on its point undoes the other side's progress
			p.progressMs -= dtMs;
			if (p.progressMs <= 0) {
				p.progressMs = 0;
				p.capturer = -1;
			}
			continue;
		}
		if (p.capturer >= 0 && p.capturer != side) {
			// the other side's progress drains first
			p.progressMs -= dtMs;
			if (p.progressMs <= 0) {
				p.progressMs = 0;
				p.capturer = side;
			}
			continue;
		}
		p.capturer = side;
		p.progressMs += dtMs;
		if (p.progressMs >= r.captureMs) {
			p.owner = side;
			p.capturer = -1;
			p.progressMs = 0;
			changed |= 1u << k;
		}
	}
	const int target = r.barTarget * 1000;
	for (int side = 0; side < kVersusSides; side++) {
		s.barMs[side] += VersusRate(s, r, side) * dtMs;
		if (s.barMs[side] > target)
			s.barMs[side] = target;
	}
	const bool full0 = s.barMs[0] >= target, full1 = s.barMs[1] >= target;
	if (full0 != full1)
		s.winner = full0 ? 0 : 1;
	return changed;
}

}  // namespace coop
