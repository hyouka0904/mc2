// SPDX-License-Identifier: GPL-3.0-only
// Two-player versus in the game (ROADMAP M7); see versus_game.h.
#include "coop/versus_game.h"
#include "coop/coopconfig.h"

#include "mclib.h"
#include "afont.h"
#include "controlgui.h"
#include "mission.h"
#include "multplyr.h"
#include "multplyr_wire.h"
#include "objmgr.h"
#include "team.h"
#include "mover.h"
#include "../res/resource.h"
#include "uiskin.h"

#include <cstdio>
#include <cstring>
#include <vector>

extern float scenarioTime;

namespace coop {

namespace {

const int kStepMs = 500;			// host steps the bars every half game second
const float kResend = 2.0f;			// game seconds between unchanged resends
const float kLogEvery = 30.0f;

VersusRules g_rules;
VersusState g_state;
bool g_active = false;
float g_nextStep = 0.0f;
float g_nextLog = 0.0f;
float g_lastSend = -100.0f;
bool g_dirty = true;
int g_shownOwner[kVersusPoints];	// owners already announced on this machine

bool IsHost() { return !MPlayer || MPlayer->isServer(); }

long HomeSide() { return Team::home ? Team::home->getId() : 0; }

char PointLetter(int k) { return (char)('A' + k); }

void LoadRules()
{
	g_rules = VersusRules();
	std::vector<char> text;
	if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "pvp.fit", text) &&
		!ParseVersusRules(text.data(), text.size(), g_rules))
		fprintf(stderr, "[versus] data/coop/pvp.fit is not a FIT file: using built-in values\n");
}

// chat lines for the points whose owner changed since this machine last looked
void Announce()
{
	const long home = HomeSide();
	for (int k = 0; k < g_state.numPoints; k++) {
		const int owner = g_state.points[k].owner;
		if (owner == g_shownOwner[k])
			continue;
		g_shownOwner[k] = owner;
		if (owner < 0)
			continue;
		char format[256], name[4] = {PointLetter(k), 0, 0, 0}, text[256];
		cLoadString(owner == home ? IDS_VS_WE_TOOK : IDS_VS_THEY_TOOK, format, 255);
		snprintf(text, sizeof(text), format, name);
		if (ControlGui::instance)
			ControlGui::instance->setChatText("", text, owner == home ? 0xf000a000 : 0xf0a00000, 0);
	}
}

void LogBars(const char* why)
{
	fprintf(stderr, "[versus] %s at %.0f s: bars %d %d, owners", why, scenarioTime, g_state.barMs[0] / 1000,
			g_state.barMs[1] / 1000);
	for (int k = 0; k < g_state.numPoints; k++)
		fprintf(stderr, " %c=%d", PointLetter(k), g_state.points[k].owner);
	fprintf(stderr, "\n");
}

}  // namespace

void VersusLoad(FitIniFile* f)
{
	VersusEnd();
	if (!f || (f->seekBlock("Versus") != NO_ERR))
		return;
	char mode[32] = "";
	f->readIdString("Mode", mode, 31);
	g_state.mode = !strcmp(mode, "capture") ? VERSUS_CAPTURE : (!strcmp(mode, "annihilate") ? VERSUS_ANNIHILATE : VERSUS_NONE);
	if (g_state.mode == VERSUS_NONE)
		return;
	long n = 0;
	f->readIdLong("NumPoints", n);
	if (n < 0)
		n = 0;
	if (n > kVersusPoints)
		n = kVersusPoints;
	for (long k = 0; k < n; k++) {
		char kx[32], ky[32], kb[32];
		snprintf(kx, sizeof(kx), "Point%ldX", k);
		snprintf(ky, sizeof(ky), "Point%ldY", k);
		snprintf(kb, sizeof(kb), "Point%ldBase", k);
		float x = 0.0f, y = 0.0f;
		long base = -1;
		if ((f->readIdFloat(kx, x) != NO_ERR) || (f->readIdFloat(ky, y) != NO_ERR))
			break;
		f->readIdLong(kb, base);
		CapturePoint& p = g_state.points[g_state.numPoints++];
		p.x = (int)x;
		p.y = (int)y;
		p.base = ((base >= 0) && (base < kVersusSides)) ? (int)base : -1;
	}
	LoadRules();
	VersusReset(g_state);
	for (int k = 0; k < kVersusPoints; k++)
		g_shownOwner[k] = g_state.points[k].owner;
	g_active = true;
	g_dirty = true;
	fprintf(stderr, "[versus] %s: %d points, capture %d ms, bar %d\n", mode, g_state.numPoints, g_rules.captureMs,
			g_rules.barTarget);
	for (int k = 0; k < g_state.numPoints; k++)
		fprintf(stderr, "[versus] point %c at %d %d base %d\n", PointLetter(k), g_state.points[k].x, g_state.points[k].y,
				g_state.points[k].base);
}

void VersusEnd()
{
	g_state = VersusState();
	g_active = false;
	g_nextStep = 0.0f;
	g_nextLog = kLogEvery;
	g_lastSend = -100.0f;
	g_dirty = true;
	for (int& o : g_shownOwner)
		o = -1;
}

bool VersusActive() { return g_active; }
int VersusMode() { return g_active ? g_state.mode : VERSUS_NONE; }
const VersusState& VersusNow() { return g_state; }
const VersusRules& VersusRulesNow() { return g_rules; }

int VersusKillBounty(bool neutralVictim, bool mech)
{
	return VersusActive() ? VersusBounty(g_rules, VersusMode(), neutralVictim, mech) : 0;
}

void VersusUpdate()
{
	if (!g_active || !IsHost() || (g_state.mode != VERSUS_CAPTURE) || !ObjectManager)
		return;
	if (scenarioTime < g_nextStep)
		return;
	g_nextStep = scenarioTime + kStepMs / 1000.0f;
	int present[kVersusPoints][kVersusSides];
	memset(present, 0, sizeof(present));
	const float r2 = (float)g_rules.radius * (float)g_rules.radius;
	const long n = ObjectManager->getNumMovers();
	for (long i = 0; i < n; i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || !m->getExists() || m->isDestroyed() || m->isDisabled())
			continue;
		const long side = m->getTeamId();
		if ((side < 0) || (side >= kVersusSides))
			continue;
		const Stuff::Vector3D p = m->getPosition();
		for (int k = 0; k < g_state.numPoints; k++) {
			const float dx = p.x - (float)g_state.points[k].x, dy = p.y - (float)g_state.points[k].y;
			if (dx * dx + dy * dy <= r2)
				present[k][side]++;
		}
	}
	const int winnerBefore = g_state.winner;
	const unsigned changed = VersusStep(g_state, g_rules, present, kStepMs);
	if (changed) {
		for (int k = 0; k < g_state.numPoints; k++)
			if (changed & (1u << k))
				fprintf(stderr, "[versus] point %c taken by side %d at %.0f s\n", PointLetter(k), g_state.points[k].owner,
						scenarioTime);
		g_dirty = true;
		Announce();
	}
	if (g_state.winner != winnerBefore) {
		g_dirty = true;
		LogBars("bar full");
	}
	if (scenarioTime >= g_nextLog) {
		g_nextLog = scenarioTime + kLogEvery;
		LogBars("status");
	}
}

int VersusWinner()
{
	return (g_active && (g_state.mode == VERSUS_CAPTURE)) ? g_state.winner : -1;
}

bool VersusNext(NetVersus& msg)
{
	memset(&msg, 0, sizeof(msg));
	if (!g_active || (g_state.mode != VERSUS_CAPTURE))
		return false;
	msg.type = MCMSG_VERSUS;
	msg.mode = (unsigned char)g_state.mode;
	msg.numPoints = (unsigned char)g_state.numPoints;
	msg.winner = (signed char)g_state.winner;
	for (int k = 0; k < kVersusPoints; k++) {
		msg.owner[k] = (signed char)g_state.points[k].owner;
		msg.capturer[k] = (signed char)g_state.points[k].capturer;
		const int p = g_state.points[k].progressMs;
		msg.progress[k] = (unsigned short)(p < 0 ? 0 : (p > 65535 ? 65535 : p));
	}
	for (int s = 0; s < kVersusSides; s++)
		msg.bar[s] = (unsigned int)(g_state.barMs[s] < 0 ? 0 : g_state.barMs[s]);
	if (!g_dirty && (scenarioTime >= g_lastSend) && (scenarioTime - g_lastSend < kResend))
		return false;
	g_dirty = false;
	g_lastSend = scenarioTime;
	return true;
}

void VersusApply(const NetVersus& msg)
{
	if (!g_active || (msg.mode != g_state.mode) || (msg.numPoints != g_state.numPoints))
		return;
	const int winnerBefore = g_state.winner;
	for (int k = 0; k < g_state.numPoints; k++) {
		const int before = g_state.points[k].owner;
		g_state.points[k].owner = msg.owner[k];
		g_state.points[k].capturer = msg.capturer[k];
		g_state.points[k].progressMs = msg.progress[k];
		if (before != g_state.points[k].owner)
			fprintf(stderr, "[versus] point %c taken by side %d at %.0f s\n", PointLetter(k), g_state.points[k].owner,
					scenarioTime);
	}
	for (int s = 0; s < kVersusSides; s++)
		g_state.barMs[s] = (int)msg.bar[s];
	g_state.winner = msg.winner;
	if (g_state.winner != winnerBefore)
		LogBars("bar full");
	Announce();
}

//---------------------------------------------------------------------------
// HUD

namespace {

const DWORD kOurs = 0xff40c040;
const DWORD kTheirs = 0xffd04030;
const DWORD kNeutral = 0xff8a8a8a;

void Box(uiskin::Element element, long x, long y, long w, long h, DWORD tint = 0xffffffff)
{
	uiskin::Draw(element, GUI_RECT{x, y, x + w, y + h}, tint);
}

void Text(aFont& font, const char* s, long x, long y, long w, DWORD color)
{
	font.render(s, x, y, w, (long)font.height() + 2, color, false, 2);	// centred
}

DWORD SideColor(int side, long home)
{
	return side < 0 ? kNeutral : (side == home ? kOurs : kTheirs);
}

}  // namespace

void DrawVersusHud(aFont& font)
{
	if (!g_active)
		return;
	const long home = HomeSide();
	const long sw = Environment.screenWidth;
	const long fh = (long)font.height() + 2;
	const long scale = (Environment.screenHeight >= 900) ? 2 : 1;
	const long top = 6 * scale;
	char line[256];
	if (g_state.mode == VERSUS_ANNIHILATE) {
		cLoadString(IDS_VS_ANNIHILATE_HUD, line, 255);
		const long w = 360 * scale;
		Box(uiskin::SCORE_PANEL, sw / 2 - w / 2, top, w, fh + 6);
		Text(font, line, sw / 2 - w / 2, top + 3, w, uiskin::TextColor(uiskin::SCORE_PANEL));
		return;
	}
	// victory bars: ours on the left, theirs on the right
	const long barW = 150 * scale, barH = 8 * scale, gap = 12 * scale;
	const long panelW = 2 * barW + 3 * gap + 60 * scale;
	const long px = sw / 2 - panelW / 2;
	Box(uiskin::SCORE_PANEL, px, top, panelW, fh * 2 + barH + 14 * scale);
	const int target = (g_rules.barTarget > 0 ? g_rules.barTarget : 1) * 1000;
	const int sides[2] = {(int)home, (int)(home ^ 1)};
	for (int i = 0; i < 2; i++) {
		const int s = sides[i] & 1;
		const long bx = (i == 0) ? px + gap : px + panelW - gap - barW;
		char label[64];
		cLoadString(i == 0 ? IDS_VS_YOU : IDS_VS_ENEMY, label, 63);
		snprintf(line, sizeof(line), "%s %d/%d", label, g_state.barMs[s] / 1000, target / 1000);
		Text(font, line, bx, top + 2, barW, i == 0 ? kOurs : kTheirs);
		Box(uiskin::SCORE_BAR, bx, top + fh + 4, barW, barH);
		const long fill = (long)((long long)barW * (g_state.barMs[s] > target ? target : g_state.barMs[s]) / target);
		Box(uiskin::BAR_FILL, bx, top + fh + 4, fill, barH, i == 0 ? kOurs : kTheirs);
	}
	// points: a box per point in its owner's colour, the capture bar under
	// it; the bases are wider and named
	char base[32];
	cLoadString(IDS_VS_BASE, base, 31);
	const long boxW = 22 * scale, baseW = (long)font.width(base) + 8 * scale, boxH = fh, pad = 4 * scale;
	long rowW = 0;
	for (int k = 0; k < g_state.numPoints; k++)
		rowW += (g_state.points[k].base >= 0 ? (baseW > boxW ? baseW : boxW) : boxW) + pad;
	long x = sw / 2 - rowW / 2;
	const long y = top + fh + barH + 8 * scale;
	for (int k = 0; k < g_state.numPoints; k++) {
		const CapturePoint& p = g_state.points[k];
		const long w = p.base >= 0 ? (baseW > boxW ? baseW : boxW) : boxW;
		Box(uiskin::SCORE_POINT, x, y, w, boxH, (SideColor(p.owner, home) & 0x00ffffff) | 0xc0000000);
		const char name[2] = {PointLetter(k), 0};
		Text(font, p.base >= 0 ? base : name, x, y + 1, w, uiskin::TextColor(uiskin::SCORE_POINT));
		if (p.capturer >= 0 && p.progressMs > 0) {
			const long f = (long)((long long)w * p.progressMs / (g_rules.captureMs > 0 ? g_rules.captureMs : 1));
			Box(uiskin::BAR_FILL, x, y + boxH - 3 * scale, f > w ? w : f, 3 * scale, SideColor(p.capturer, home));
		}
		x += w + pad;
	}
}

}  // namespace coop
