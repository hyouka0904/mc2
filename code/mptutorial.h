// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorials in the LAN room (ROADMAP M2 S6). Only the new modes have
// one (data/tutorial/<mode>.fit); the original multiplayer game never shows
// any of this.
//
// Entering a new mode's room asks once per game run "would you like to see
// the tutorial? yes / no / don't ask again"; "don't ask again" is kept in
// the settings (prefs.modeTutorialsOff). The room's Tutorial button starts
// it any time. A card frames part of the screen and explains it; a click
// or Enter moves on, Esc skips the rest. Nothing is sent to the network:
// the room goes on behind the cards.
#pragma once

#include "coop/tutorial.h"
#include "afont.h"

class ModeTutorial {
public:
	void init();

	// The room of `key` (coop::TutorialKey: a mode, or an M5 mission on
	// its map) is showing and free of other dialogs.
	void offer(int key);
	void start(int key);
	bool active() const { return state != OFF; }
	void close() { state = OFF; }	// leaving the room: no message

	// Input while active (the room ignores the mouse and keys meanwhile).
	void update();
	void render();

	// The room's Tutorial button: drawn and clicked here.
	static const int kButtonLeft = 20, kButtonTop = 425, kButtonRight = 96, kButtonBottom = 474;
	void renderButton(bool enabled);
	bool buttonClicked() const;

private:
	enum State { OFF, ASK, CARD };
	void finish(const char* why);

	State			state = OFF;
	int				mode = 0;		// tutorial key
	int				step = 0;
	coop::Tutorial	data = {};
	unsigned		askedThisRun = 0;	// bit per key
	aFont			font;
	aFont			buttonFont;
};
