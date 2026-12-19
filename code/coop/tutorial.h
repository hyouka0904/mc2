// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorials (ROADMAP M2 S6): data/tutorial/<mode>.fit, one hint card
// per step. Each step names the screen it belongs to, the area to frame,
// the string to show and what moves on to the next card. The content of
// each mode is written in that mode's milestone; the parser has no engine
// dependency (unit_tutorial compiles it alone).
//
//   FITini
//   [Step0]
//   st Screen = "room"          // only "room" so far
//   l X = 25                    // framed area, 800x600 window pixels
//   l Y = 85
//   l W = 460
//   l H = 85
//   l Text = 60135              // string resource (IDS_*)
//   st Next = "click"           // "click": a click or Enter
//   [Step1]
//   ...
//   FITend
//
// Steps are taken in block order ([Step0], [Step1], ...); a gap ends the
// list. A step without Text is dropped.
#pragma once

#include <cstddef>

namespace coop {

enum TutorialNext : unsigned char {
	NEXT_CLICK = 0,		// a click anywhere or Enter
};

struct TutorialStep {
	char			screen[16];
	int				x, y, w, h;
	int				textId;
	TutorialNext	next;
};

const int kMaxTutorialSteps = 16;

struct Tutorial {
	int				count;
	TutorialStep	steps[kMaxTutorialSteps];
};

// False (count 0) when the text is not a FIT file.
bool ParseTutorial(const char* text, size_t len, Tutorial& out);

// A tutorial key is a mode (MODE_COOP .. MODE_COUNT - 1) or, after them,
// one of the M5 co-op missions (escort, salvage, scout): a co-op room on a
// generated map of that kind shows the mission's cards (M5 K4); a versus
// room on a generated capture or annihilation map shows that mode's (M7).
const int kMissionTutorials = 5;	// escort, salvage, scout (M5), pvp_capture, pvp_annihilate (M7)

// The key for a room: the mission's when `map` is an M5 generated map in
// a co-op room or an M7 one in a versus room, else the mode.
int TutorialKey(int mode, const char* map);

// "coop", "escort", ...: the file name under data/tutorial; null for no key.
const char* TutorialName(int key);

// Reads data/tutorial/<TutorialName(key)>.fit through the game's file
// system (coopconfig_load.cpp). False when there is no such tutorial.
bool TutorialLoad(int key, Tutorial& out);

} // namespace coop
