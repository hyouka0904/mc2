// SPDX-License-Identifier: GPL-3.0-only
#include "gos_script.h"
#include "mptutorial.h"
#include "missiontutorial.h"

#include "mclib.h"
#include "utilities.h"
#include "userinput.h"
#include "prefs.h"
#include "../res/resource.h"
#include "coop/coopconfig.h"

#include <algorithm>
#include <cstdio>

// Frame and border colours (ARGB, as the text).
static const DWORD kFrame = 0xffffd000;		// yellow frame
static const DWORD kBorder = 0xffff941e;		// orange border
static const DWORD kText = 0xffffffff;
static const DWORD kHint = 0xffb0b0b0;
static const DWORD kLabel = 0xffff941e;			// orange label
static const DWORD kLabelHover = 0xffffb14a;

static const GUI_RECT kAskBox = {170, 200, 630, 370};
static const GUI_RECT kAskButtons[3] = {
	{185, 322, 325, 354}, {330, 322, 470, 354}, {475, 322, 615, 354}};	// yes, no, never
static const int kAskLabels[3] = {IDS_TUTORIAL_YES, IDS_TUTORIAL_NO, IDS_TUTORIAL_NEVER};
// Ids for test scripts (gos_script.h): these buttons are drawn here, not
// by aButton. Yes, No, Don't ask again, then the room's Tutorial button.
static const long kAskScriptIds[3] = {1000300, 1000301, 1000302};
static const long kTutorialButtonScriptId = 1000303;

static bool Inside(const GUI_RECT& r, long x, long y)
{
	return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

static bool Released(gosEnum_KeyIndex key)
{
	return gos_GetKeyStatus(key) == KEY_RELEASED;
}

void ModeTutorial::init()
{
	font.init(IDS_CHAT_FONT);
	buttonFont.init(IDS_MP_PARAM_QUICKSTART_FONT);
	state = OFF;
}

void ModeTutorial::offer(int newMode)
{
	if (state != OFF || !coop::TutorialName(newMode))
		return;
	const unsigned bit = 1u << newMode;
	if (askedThisRun & bit)
		return;
	askedThisRun |= bit;
	if (prefs.modeTutorialsOff & bit)
		return;
	coop::Tutorial t;
	if (!coop::TutorialLoad(newMode, t))
		return;		// this mode has no tutorial yet
	mode = newMode;
	state = ASK;
	fprintf(stderr, "[tutorial] ask %s\n", coop::TutorialName(mode));
}

void ModeTutorial::start(int newMode)
{
	coop::Tutorial all;
	if (!coop::TutorialLoad(newMode, all))
		return;
	// the mission's cards show in the next mission (code/missiontutorial.h)
	MissionTutorialQueue(newMode);
	data = coop::TutorialOnScreen(all, "room");
	mode = newMode;
	if (data.count == 0)
	{
		finish("done (mission cards only)");	// else the question would stay up
		return;
	}
	step = 0;
	state = CARD;
	fprintf(stderr, "[tutorial] %s step 1/%d\n", coop::TutorialName(mode), data.count);
}

void ModeTutorial::finish(const char* why)
{
	state = OFF;
	fprintf(stderr, "[tutorial] %s %s\n", coop::TutorialName(mode), why);
}

void ModeTutorial::update()
{
	const long x = userInput->getMouseX(), y = userInput->getMouseY();
	const bool click = userInput->leftMouseReleased();
	if (state == ASK)
	{
		int choice = -1;
		if (click)
			for (int i = 0; i < 3; ++i)
				if (Inside(kAskButtons[i], x, y))
					choice = i;
		if (Released(KEY_ESCAPE))
			choice = 1;
		else if (Released(KEY_RETURN))
			choice = 0;
		if (choice == 0)
			start(mode);
		else if (choice == 1)
			finish("declined");
		else if (choice == 2)
		{
			prefs.modeTutorialsOff |= 1L << mode;
			prefs.save();
			finish("never ask again");
		}
	}
	else if (state == CARD)
	{
		if (Released(KEY_ESCAPE))
		{
			MissionTutorialQueue(-1);	// skipped: no mission cards either
			finish("skipped");
		}
		else if (click || Released(KEY_RETURN))
		{
			if (++step >= data.count)
				finish("done");
			else
				fprintf(stderr, "[tutorial] %s step %d/%d\n", coop::TutorialName(mode),
						step + 1, data.count);
		}
	}
}

void ModeTutorial::render()
{
	char text[1024];
	if (state == ASK)
	{
		const GUI_RECT screen = {0, 0, Environment.screenWidth, Environment.screenHeight};
		drawRect(screen, 0x90000000);
		drawRect(kAskBox, 0xf0000000);
		drawEmptyRect(kAskBox, kBorder, kBorder);
		cLoadString(IDS_TUTORIAL_ASK, text, sizeof(text) - 1);
		const int w = kAskBox.right - kAskBox.left - 40;
		font.render(text, kAskBox.left + 20, kAskBox.top + 24, w, 90, kText, false, 0);
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		for (int i = 0; i < 3; ++i)
		{
			const GUI_RECT& b = kAskButtons[i];
			gos_ScriptNoteButton(kAskScriptIds[i], (float)b.left, (float)b.top, (float)b.right, (float)b.bottom);
			const bool hover = Inside(b, mx, my);
			const DWORD border = hover ? 0xffffb14a : kBorder;
			drawEmptyRect(b, border, border);
			cLoadString(kAskLabels[i], text, sizeof(text) - 1);
			DWORD tw, th;
			buttonFont.getSize(tw, th, text);
			const int left = b.left + (b.right - b.left - (int)tw) / 2;
			const int top = b.top + (b.bottom - b.top - (int)th) / 2;
			buttonFont.render(text, left, top, b.right - left, b.bottom - top, hover ? kLabelHover : kLabel,
							  false, 0);
		}
		return;
	}
	if (state != CARD || step >= data.count)
		return;

	const coop::TutorialStep& s = data.steps[step];
	const long sw = Environment.screenWidth, sh = Environment.screenHeight;
	const bool framed = s.w > 0 && s.h > 0;	// a step without a frame: a card in the middle
	const GUI_RECT frame = framed ? GUI_RECT{s.x, s.y, s.x + s.w, s.y + s.h}
								  : GUI_RECT{sw / 2, sh / 2, sw / 2, sh / 2};
	// dim everything but the framed area
	const DWORD dim = 0xa0000000;
	drawRect({0, 0, sw, frame.top}, dim);
	drawRect({0, frame.bottom, sw, sh}, dim);
	drawRect({0, frame.top, frame.left, frame.bottom}, dim);
	drawRect({frame.right, frame.top, sw, frame.bottom}, dim);
	if (framed) {
		drawEmptyRect(frame, kFrame, kFrame);
		drawEmptyRect({frame.left - 1, frame.top - 1, frame.right + 1, frame.bottom + 1}, kFrame, kFrame);
	}

	// the card: under the frame, else above it, else in the middle
	const long width = 420, padding = 10, inner = width - 2 * padding;
	cLoadString(s.textId, text, sizeof(text) - 1);
	char format[256], hint[256];
	cLoadString(IDS_TUTORIAL_HINT, format, sizeof(format) - 1);
	snprintf(hint, sizeof(hint), format, step + 1, data.count);
	const long textH = (long)font.height(text, inner);
	const long hintH = (long)font.height(hint, inner);
	const long height = textH + hintH + 3 * padding + 4;
	long top = frame.bottom + 8;
	if (top + height > sh - 8)
		top = frame.top - height - 8;
	if (top < 8 || !framed)
		top = (sh - height) / 2;
	long left = std::min<long>(std::max<long>(frame.left, 8), sw - width - 8);
	if (!framed)
		left = (sw - width) / 2;
	const GUI_RECT card = {left, top, left + width, top + height};
	drawRect(card, 0xf0000000);
	drawEmptyRect(card, kBorder, kBorder);
	font.render(text, left + padding, top + padding, inner, textH + 4, kText, false, 0);
	font.render(hint, left + padding, top + 2 * padding + textH + 4, inner, hintH + 4, kHint, false, 0);
}

void ModeTutorial::renderButton(bool enabled)
{
	const GUI_RECT b = {kButtonLeft, kButtonTop, kButtonRight, kButtonBottom};
	gos_ScriptNoteButton(kTutorialButtonScriptId, (float)b.left, (float)b.top, (float)b.right, (float)b.bottom);
	const bool hover = enabled && Inside(b, userInput->getMouseX(), userInput->getMouseY());
	const DWORD border = !enabled ? 0xff858585 : hover ? 0xffffb14a : kBorder;
	drawEmptyRect(b, border, border);
	char text[64];
	cLoadString(IDS_TUTORIAL_BUTTON, text, sizeof(text) - 1);
	DWORD tw, th;
	buttonFont.getSize(tw, th, text);
	const int left = b.left + (b.right - b.left - (int)tw) / 2;
	const int top = b.top + (b.bottom - b.top - (int)th) / 2;
	buttonFont.render(text, std::max(left, (int)b.left + 2), top, b.right - left + 8, b.bottom - top,
					  !enabled ? 0xff858585 : hover ? kLabelHover : kLabel, false, 0);
}

bool ModeTutorial::buttonClicked() const
{
	const GUI_RECT b = {kButtonLeft, kButtonTop, kButtonRight, kButtonBottom};
	return state == OFF && userInput->leftMouseReleased() &&
		   Inside(b, userInput->getMouseX(), userInput->getMouseY());
}
