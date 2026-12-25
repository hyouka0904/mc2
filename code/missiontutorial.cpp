// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorials in the mission; see missiontutorial.h.
#include "missiontutorial.h"

#include "mclib.h"
#include "afont.h"
#include "utilities.h"
#include "../res/resource.h"
#include "coop/tutorial.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

extern float scenarioTime;

namespace {

int g_queued = -1;				// key whose mission cards are due
int g_key = -1;					// key of the cards showing
coop::Tutorial g_cards = {};
int g_step = 0;
float g_stepStart = 0.0f;		// mission second the card came up
bool g_eventSeen = false;
// made on first use and kept: a static aFont would free its font after
// the font system has shut down
aFont* g_font = nullptr;

const DWORD kFrame = 0xffffd000;	// as the room's cards
const DWORD kBorder = 0xffff941e;
const DWORD kText = 0xffffffff;
const DWORD kHint = 0xffb0b0b0;

bool Showing() { return g_key >= 0 && g_step < g_cards.count; }

void Next(const char* why)
{
	if (++g_step >= g_cards.count) {
		fprintf(stderr, "[tutorial] %s mission done\n", coop::TutorialName(g_key));
		g_key = -1;
		return;
	}
	g_stepStart = scenarioTime;
	g_eventSeen = false;
	fprintf(stderr, "[tutorial] %s mission step %d/%d (%s)\n", coop::TutorialName(g_key), g_step + 1, g_cards.count,
			why);
}

}  // namespace

void MissionTutorialQueue(int key)
{
	g_queued = key;
}

void MissionTutorialBegin(int key)
{
	g_key = -1;
	if (g_queued < 0)
		return;
	coop::Tutorial all;
	const bool same = g_queued == key;
	g_queued = -1;	// once
	if (!same)
		return;
	if (!coop::TutorialLoad(key, all))
		return;
	g_cards = coop::TutorialOnScreen(all, "mission");
	if (g_cards.count == 0)
		return;
	g_key = key;
	g_step = 0;
	g_stepStart = scenarioTime;
	g_eventSeen = false;
	fprintf(stderr, "[tutorial] %s mission step 1/%d\n", coop::TutorialName(g_key), g_cards.count);
}

void MissionTutorialEvent(const char* name)
{
	if (!Showing() || !name)
		return;
	const coop::TutorialStep& s = g_cards.steps[g_step];
	if (s.next == coop::NEXT_EVENT && std::strcmp(s.event, name) == 0)
		g_eventSeen = true;
}

void MissionTutorialRender()
{
	if (!Showing())
		return;
	const coop::TutorialStep& s = g_cards.steps[g_step];
	if (scenarioTime < g_stepStart)
		g_stepStart = scenarioTime;	// a new mission's clock
	const float shown = scenarioTime - g_stepStart;
	// what moves it on: a click waits a fixed time here (clicks are the game's)
	const int seconds = s.next == coop::NEXT_CLICK ? coop::kMissionStepSeconds : s.seconds;
	if (s.next == coop::NEXT_EVENT && g_eventSeen) {
		Next(s.event);
		return;
	}
	if (seconds > 0 && shown >= (float)seconds) {
		Next("time");
		return;
	}
	if (!g_font) {
		g_font = new aFont;
		g_font->init(IDS_CHAT_FONT);
	}
	aFont& font = *g_font;
	// the frame: 800x600 coordinates on the mission's screen
	const long sw = Environment.screenWidth, sh = Environment.screenHeight;
	const bool framed = s.w > 0 && s.h > 0;
	GUI_RECT frame = {sw / 2, 40, sw / 2, 40};
	if (framed) {
		frame = GUI_RECT{s.x * sw / 800, s.y * sh / 600, (s.x + s.w) * sw / 800, (s.y + s.h) * sh / 600};
		drawEmptyRect(frame, kFrame, kFrame);
		drawEmptyRect({frame.left - 1, frame.top - 1, frame.right + 1, frame.bottom + 1}, kFrame, kFrame);
	}
	// the card: under the frame, else above it; unframed at the top centre
	char text[1024], format[64], hint[96];
	cLoadString(s.textId, text, sizeof(text) - 1);
	cLoadString(IDS_TUTORIAL_MISSION_HINT, format, sizeof(format) - 1);
	snprintf(hint, sizeof(hint), format, g_step + 1, g_cards.count);
	const long width = 420, padding = 10, inner = width - 2 * padding;
	const long textH = (long)font.height(text, inner);
	const long hintH = (long)font.height(hint, inner);
	const long height = textH + hintH + 3 * padding + 4;
	long top = framed ? frame.bottom + 8 : 40;
	if (framed && top + height > sh - 8)
		top = frame.top - height - 8;
	top = std::max<long>(top, 8);
	long left = framed ? std::min<long>(std::max<long>(frame.left, 8), sw - width - 8) : (sw - width) / 2;
	const GUI_RECT card = {left, top, left + width, top + height};
	drawRect(card, 0xe0000000);
	drawEmptyRect(card, kBorder, kBorder);
	font.render(text, left + padding, top + padding, inner, textH + 4, kText, false, 0);
	// a bar under the hint: the time left
	font.render(hint, left + padding, top + 2 * padding + textH + 4, inner, hintH + 4, kHint, false, 0);
	if (seconds > 0) {
		const float frac = std::min(1.0f, shown / (float)seconds);
		const long barTop = card.bottom - 4;
		drawRect({left + 1, barTop, left + 1 + (long)((width - 2) * (1.0f - frac)), card.bottom - 1}, kBorder);
	}
}
