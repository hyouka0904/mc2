// SPDX-License-Identifier: GPL-3.0-only
// Two-player versus (ROADMAP M7): capture points and victory bars.
//
// Each side has a base; the map may have neutral capture points. A point's
// capture bar fills while only one side has units inside, holds while both
// have, and drains slowly while nobody is there. A full bar makes the point
// that side's. Each side has a victory bar: it fills for every neutral
// point the side holds and much faster while it holds the other side's
// base (holding only its own base fills nothing). A full victory bar wins.
// Destroying the other side's headquarters (an objective of the map) or
// all of its units wins in both modes (code/multplyr_sync.cpp).
//
// Only the host runs VersusStep, on whole milliseconds, and sends the state
// to the clients (MCMSG_VERSUS): the clients only draw it, so the machines
// cannot disagree. No engine dependency: unit_versus compiles it alone.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace coop {

const int kVersusSides = 2;
const int kVersusPoints = 8;

enum VersusMode {
	VERSUS_NONE = 0,
	VERSUS_CAPTURE = 1,		// capture points and victory bars (letter v)
	VERSUS_ANNIHILATE = 2,	// destroy every enemy 'Mech or the headquarters (letter w)
};

struct VersusRules {
	int captureMs = 15000;		// ms one side alone needs to take a point
	int drainPercent = 50;		// an empty point's bar drains at this share of the capture speed
	int neutralRate = 1;		// victory units a second for each neutral point held
	int baseRate = 4;			// ... while holding the other side's base
	int barTarget = 300;		// victory units to win
	int radius = 400;			// world units around a point's centre
	// annihilate: resource points for killing a neutral unit ([Annihilate])
	int bountyVehicle = 1500;	// a vehicle or turret
	int bountyMech = 4000;		// a 'Mech
};

// The resource points a side's kill earns in `mode` (VERSUS_*): only
// annihilate pays, and only for neutral units.
int VersusBounty(const VersusRules& rules, int mode, bool neutralVictim, bool mech);

struct CapturePoint {
	int x = 0, y = 0;			// world position
	int base = -1;				// the side whose base this is, -1 neutral
	int owner = -1;				// -1 nobody
	int capturer = -1;			// the side filling the capture bar
	int progressMs = 0;			// capture bar, 0..captureMs
};

struct VersusState {
	int mode = VERSUS_NONE;
	int numPoints = 0;
	CapturePoint points[kVersusPoints];
	int barMs[kVersusSides] = {0, 0};	// victory units x 1000
	int winner = -1;					// the side whose victory bar is full
};

// "[Capture]" and "[Annihilate]" of data/coop/pvp.fit; false when the text is not a FIT file
// (the rules keep their defaults).
bool ParseVersusRules(const char* text, size_t len, VersusRules& rules);

// Bases start owned by their side.
void VersusReset(VersusState& s);

// Victory units a second the side earns with the points it holds now.
int VersusRate(const VersusState& s, const VersusRules& r, int side);

// One step of dtMs. present[k][side]: that side's live units inside point k.
// Returns a bit per point whose owner changed.
unsigned VersusStep(VersusState& s, const VersusRules& r, const int present[kVersusPoints][kVersusSides], int dtMs);

}  // namespace coop
