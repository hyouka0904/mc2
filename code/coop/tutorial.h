// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorials (ROADMAP M2 S6): data/tutorial/<mode>.fit, one hint card
// per step. Each step names the screen it belongs to, the area to frame,
// the string to show and what moves on to the next card. The content of
// each mode is written in that mode's milestone; the parser has no engine
// dependency (unit_tutorial compiles it alone).
//
//   FITini
//   [Step0]
//   st Screen = "room"          // "room" (default) or "mission"
//   l X = 25                    // framed area, 800x600 window pixels
//   l Y = 85
//   l W = 460
//   l H = 85
//   l Text = 60135              // string resource (IDS_*)
//   st Next = "click"           // "click": a click or Enter (room)
//                               // "time 12": after 12 seconds
//                               // "event stats 25": when the game says
//                               //   "stats" happened, or after 25 seconds
//   [Step1]
//   ...
//   FITend
//
// Steps are taken in block order ([Step0], [Step1], ...); a gap ends the
// list. A step without Text is dropped.
//
// The room shows the "room" steps (code/mptutorial.h). Once a player has
// started a room's tutorial, the "mission" steps show when the next
// mission starts (code/missiontutorial.h): the world goes on and clicks
// and keys stay the game's, so a mission step moves on by time or by a
// game event (a "click" step there waits kMissionStepSeconds).
#pragma once

#include <cstddef>

namespace coop {

enum TutorialNext : unsigned char {
	NEXT_CLICK = 0,		// a click anywhere or Enter
	NEXT_TIME = 1,		// after `seconds`
	NEXT_EVENT = 2,		// when the game reports `event`, or after `seconds` (0: never)
};

const int kMissionStepSeconds = 10;

struct TutorialStep {
	char			screen[16];
	int				x, y, w, h;
	int				textId;
	TutorialNext	next;
	int				seconds;
	char			event[16];
};

const int kMaxTutorialSteps = 16;

struct Tutorial {
	int				count;
	TutorialStep	steps[kMaxTutorialSteps];
};

// False (count 0) when the text is not a FIT file.
bool ParseTutorial(const char* text, size_t len, Tutorial& out);
// The steps of one screen ("room", "mission"), in order.
Tutorial TutorialOnScreen(const Tutorial& all, const char* screen);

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
