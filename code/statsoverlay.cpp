//***************************************************************************
// Hold-Tab match stats panel (F12); see statsoverlay.h.
//***************************************************************************

#include "statsoverlay.h"
#include "mclib.h"
#include "afont.h"
#include "comndr.h"
#include "matchstats.h"
#include "mission.h"
#include "mover.h"
#include "multplyr.h"
#include "objmgr.h"
#include "team.h"
#include "../res/resource.h"
#include <cstdio>
#include <cstring>

namespace {

// 11 x 11 pixel icons, one colour each ('x' = lit).
const char* const kIconKill[11] = {
	"x....x....x", ".x...x...x.", "..x.xxx.x..", "...xx.xx...", "..xx...xx..", "xxx.....xxx",
	"..xx...xx..", "...xx.xx...", "..x.xxx.x..", ".x...x...x.", "x....x....x" };
const char* const kIconLoss[11] = {	// skull
	"...........", "...xxxxx...", "..xxxxxxx..", ".xxxxxxxxx.", ".x..xxx..x.", ".x..xxx..x.",
	".xxxx.xxxx.", "..xxxxxxx..", "...x.x.x...", "...xxxxx...", "..........." };
const char* const kIconDealt[11] = {	// crosshair
	".....x.....", "...xxxxx...", "..x..x..x..", ".x...x...x.", ".x.......x.", "xxxx...xxxx",
	".x.......x.", ".x...x...x.", "..x..x..x..", "...xxxxx...", ".....x....." };
const char* const kIconTaken[11] = {	// cracked shield
	"xxxxxxxxxxx", "xxxxxx.xxxx", "xxxxx.xxxxx", "xxxx..xxxxx", "xxxxx..xxxx", ".xxxx.xxxx.",
	".xxx.xxxxx.", "..xxxxxxx..", "..xxxxxxx..", "...xxxxx...", "....xxx...." };

const DWORD kIconColor = 0xffffa020;	// every icon orange
const DWORD kPanelColor = 0xa0080c10;	// semi-transparent
const DWORD kBorderColor = 0x60a0c8e6;
const DWORD kTextColor = 0xffe8e8e8;
const DWORD kDimColor = 0xff7a7a7a;
const DWORD kSelfColor = 0xffffe080;
const DWORD kSelfRowColor = 0x2effd040;
const DWORD kHeaderColor = 0xffcfe3f3;

// The untextured quad shader (gos_vertex.frag) shows vertex colours with red
// and blue swapped; swap them here so the panel shows the colours above.
DWORD QuadColor (DWORD argb) {
	return((argb & 0xff00ff00) | ((argb & 0x00ff0000) >> 16) | ((argb & 0x000000ff) << 16));
}

void Fill (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, QuadColor(color));
}

// Player colours (MPlayer->colors) go straight to drawRect, as the room and
// the results screen draw them.
void FillPlayerColor (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, color | 0xff000000);
}

void DrawIcon (const char* const rows[11], long x, long y, long px, DWORD color) {
	for (long r = 0; r < 11; r++)
		for (long c = 0; c < 11; c++)
			if (rows[r][c] == 'x')
				Fill(x + c * px, y + r * px, px, px, color);
}

DWORD PingColor (long ms) {
	if (ms < 60)
		return(0xff5be05b);
	return((ms <= 150) ? 0xffffd040 : 0xffff5040);
}

// Three bars, x/y = top left of an 11 x 11 cell.
void DrawPingBars (long x, long y, long px, long bars, DWORD color) {
	static const long kBarX[3] = { 2, 5, 8 };
	static const long kBarTop[3] = { 6, 3, 0 };
	for (long i = 0; i < 3; i++)
		Fill(x + kBarX[i] * px, y + kBarTop[i] * px, 2 * px, (10 - kBarTop[i]) * px,
			(i < bars) ? color : 0xff333333);
}

void Text (aFont& font, const char* s, long x, long y, long w, DWORD color, int align) {
	font.render(s, x, y, w, (long)font.height() + 2, color, false, align);
}

void FormatNumber (long n, char* out, size_t size) {
	char digits[24];
	snprintf(digits, sizeof(digits), "%ld", n < 0 ? 0 : n);
	const size_t len = strlen(digits);
	size_t o = 0;
	for (size_t i = 0; (i < len) && (o + 2 < size); i++) {
		if (i && ((len - i) % 3 == 0))
			out[o++] = ',';
		out[o++] = digits[i];
	}
	out[o] = '\0';
}

void FormatClock (float seconds, char* out, size_t size) {
	int s = (int)(seconds < 0.0f ? 0.0f : (seconds > 359999.0f ? 359999.0f : seconds));
	snprintf(out, size, "%02d:%02d", (s / 60) % 6000, s % 60);
}

// Right side of the title: time left, or time played when there is no limit.
void TimeText (char* out, size_t size) {
	char clock[16];
	char fmt[64];
	if (mission && (mission->m_timeLimit > 0)) {
		FormatClock(mission->m_timeLimit - scenarioTime, clock, sizeof(clock));
		cLoadString(IDS_STATS_TIME_LEFT, fmt, sizeof(fmt));
	}
	else {
		FormatClock(scenarioTime, clock, sizeof(clock));
		cLoadString(IDS_STATS_TIME_ELAPSED, fmt, sizeof(fmt));
	}
	snprintf(out, size, fmt, clock);
}

void ModeText (char* out, size_t size) {
	out[0] = '\0';
	if (!MPlayer)
		return;
	char mode[128];
	if (MPlayer->missionSettings.gameMode != 0)
		cLoadString(IDS_MP_LM_COOP, mode, sizeof(mode));
	else
		cLoadString(IDS_MP_LM_TYPE0 + MPlayer->missionSettings.missionType, mode, sizeof(mode));
	snprintf(out, size, "%s  -  %s", mode, MPlayer->missionSettings.name);
}

// Does this commander still have a mech or vehicle in the fight?
bool HasLiveUnits (long cid) {
	if (!ObjectManager)
		return(true);
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (m && (m->getCommanderId() == cid) && !m->isDestroyed() && !m->isDisabled())
			return(true);
	}
	return(false);
}

// Single player: count mechs, as the host does for LAN players.
void LocalKillsLosses (long& kills, long& losses) {
	kills = losses = 0;
	if (!ObjectManager || !Team::home || !Commander::home)
		return;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || (m->getObjectClass() != BATTLEMECH) || !(m->isDestroyed() || m->isDisabled()))
			continue;
		if (m->getCommanderId() == Commander::home->getId())
			losses++;
		else if (m->getTeam() && Team::home->isEnemy(m->getTeam()))
			kills++;
	}
}

struct Layout {
	long scale;		// icon pixel size
	long rowH;
	long x, w;		// panel
	long colX[6];	// column centres; 0 = name (left edge)
};

void DrawSinglePlayer (aFont& font) {
	const long sw = Environment.screenWidth;
	const long sh = Environment.screenHeight;
	const long px = (sh >= 900) ? 4 : 3;
	const long pad = 4 * px;
	const long fh = (long)font.height();
	static const long labels[4] = { IDS_STATS_KILLS, IDS_STATS_LOSSES, IDS_STATS_DEALT, IDS_STATS_TAKEN };
	char buf[128];
	long colW = 30 * px;
	for (long i = 0; i < 4; i++) {
		cLoadString(labels[i], buf, sizeof(buf));
		const long lw = (long)font.width(buf) + 4 * px;
		colW = (lw > colW) ? lw : colW;
	}
	const long w = 4 * colW + 2 * pad;
	const long h = pad + fh + pad + 11 * px + pad + fh + pad / 2 + fh + pad;
	const long x = (sw - w) / 2;
	const long y = sh / 5;
	Fill(x, y, w, h, kPanelColor);
	drawEmptyRect(GUI_RECT{ x, y, x + w, y + h }, QuadColor(kBorderColor), QuadColor(kBorderColor));

	TimeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 1);

	long kills, losses;
	LocalKillsLosses(kills, losses);
	const long cid = Commander::home ? Commander::home->getId() : 0;
	const long values[4] = { kills, losses, matchstats::DamageDealt(cid), matchstats::DamageTaken(cid) };
	const char* const* icons[4] = { kIconKill, kIconLoss, kIconDealt, kIconTaken };
	const long iconY = y + pad + fh + pad;
	for (long i = 0; i < 4; i++) {
		const long cx = x + pad + i * colW;
		DrawIcon(icons[i], cx + (colW - 11 * px) / 2, iconY, px, kIconColor);
		FormatNumber(values[i], buf, sizeof(buf));
		Text(font, buf, cx, iconY + 11 * px + pad, colW, kTextColor, 2);
		cLoadString(labels[i], buf, sizeof(buf));
		Text(font, buf, cx, iconY + 11 * px + pad + fh + pad / 2, colW, kHeaderColor, 2);
	}
}

void DrawMultiplayer (aFont& font) {
	const long sw = Environment.screenWidth;
	const long sh = Environment.screenHeight;
	const long px = (sh >= 900) ? 3 : 2;
	const long fh = (long)font.height();
	const long rowH = ((fh > 11 * px) ? fh : 11 * px) + 3 * px;
	const long pad = 5 * px;
	const long w = (sw * 2 / 3 < 270 * px) ? sw * 2 / 3 : 270 * px;
	const long x = (sw - w) / 2;
	const long y = sh / 9;

	// Rows: every player who joined, grouped by team.
	long order[MAX_MC_PLAYERS];
	long numRows = 0, numTeams = 0;
	for (long t = 0; t < MAX_TEAMS; t++) {
		bool any = false;
		for (long i = 0; i < MAX_MC_PLAYERS; i++)
			if (IsHumanPlayer(MPlayer->playerInfo[i]) && (MPlayer->playerInfo[i].team == t)) {
				order[numRows++] = i;
				any = true;
			}
		numTeams += any ? 1 : 0;
	}
	const long h = pad + rowH + rowH + numTeams * rowH + numRows * rowH + pad;
	Fill(x, y, w, h, kPanelColor);
	drawEmptyRect(GUI_RECT{ x, y, x + w, y + h }, QuadColor(kBorderColor), QuadColor(kBorderColor));

	char buf[160];
	ModeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 0);
	TimeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 1);

	// Columns: name takes 38%, the five numbers share the rest.
	const long inner = w - 2 * pad;
	const long nameW = inner * 38 / 100;
	const long colW = (inner - nameW) / 5;
	long colX[5];
	for (long c = 0; c < 5; c++)
		colX[c] = x + pad + nameW + c * colW;
	long cy = y + pad + rowH;
	const char* const* icons[4] = { kIconKill, kIconLoss, kIconDealt, kIconTaken };
	for (long c = 0; c < 4; c++)
		DrawIcon(icons[c], colX[c] + (colW - 11 * px) / 2, cy, px, kIconColor);
	DrawPingBars(colX[4] + (colW - 11 * px) / 2, cy, px, 3, kIconColor);
	cy += rowH;

	long row = 0;
	for (long t = 0; t < MAX_TEAMS; t++) {
		long teamKills = 0, first = -1;
		for (long r = row; r < numRows; r++) {
			const MC2Player& p = MPlayer->playerInfo[order[r]];
			if (p.team != t)
				break;
			if (first < 0)
				first = order[r];
			teamKills += p.kills;
		}
		if (first < 0)
			continue;
		const DWORD teamColor = MPlayer->colors[MPlayer->playerInfo[first].baseColor[BASECOLOR_TEAM]];
		char fmt[64];
		cLoadString(IDS_STATS_TEAM, fmt, sizeof(fmt));
		snprintf(buf, sizeof(buf), fmt, (int)(t + 1), (int)teamKills);
		Text(font, buf, x + pad + 2 * px, cy + (rowH - fh) / 2, inner, kHeaderColor, 0);
		FillPlayerColor(x + pad, cy + rowH - px, inner, px > 2 ? 2 : 1, teamColor);
		cy += rowH;
		for (; (row < numRows) && (MPlayer->playerInfo[order[row]].team == t); row++) {
			const long cid = order[row];
			const MC2Player& p = MPlayer->playerInfo[cid];
			const bool self = (cid == MPlayer->commanderID);
			const bool out = p.leftSession || !HasLiveUnits(cid);
			if (self)
				Fill(x + pad, cy, inner, rowH, kSelfRowColor);
			const DWORD color = out ? kDimColor : (self ? kSelfColor : kTextColor);
			const long ty = cy + (rowH - fh) / 2;
			FillPlayerColor(x + pad + 2 * px, cy + (rowH - 4 * px) / 2, 4 * px, 4 * px,
				MPlayer->colors[p.baseColor[BASECOLOR_SELF]]);
			Text(font, p.name, x + pad + 9 * px, ty, nameW - 9 * px, color, 0);
			const long values[4] = { p.kills, p.losses, matchstats::DamageDealt(cid), matchstats::DamageTaken(cid) };
			for (long c = 0; c < 4; c++) {
				FormatNumber(values[c], buf, sizeof(buf));
				Text(font, buf, colX[c], ty, colW, color, 2);
			}
			if (!p.leftSession) {
				const long ms = MPlayer->playerPingMs(cid);
				const long bars = (ms < 60) ? 3 : ((ms <= 150) ? 2 : 1);
				DrawPingBars(colX[4] + px, cy + (rowH - 11 * px) / 2, px, bars, PingColor(ms));
				snprintf(buf, sizeof(buf), "%ld", ms);
				Text(font, buf, colX[4] + 13 * px, ty, colW - 13 * px, color, 0);
			}
			cy += rowH;
		}
	}
}

} // namespace

void DrawMatchStatsOverlay (aFont& font) {
	if (MPlayer)
		DrawMultiplayer(font);
	else
		DrawSinglePlayer(font);
}

void LogMatchStats (void) {
	fprintf(stderr, "[stats] panel shown\n");
	if (!MPlayer) {
		long kills, losses;
		LocalKillsLosses(kills, losses);
		const long cid = Commander::home ? Commander::home->getId() : 0;
		fprintf(stderr, "[stats] self kills %ld losses %ld dealt %ld taken %ld\n", kills, losses,
			matchstats::DamageDealt(cid), matchstats::DamageTaken(cid));
		return;
	}
	for (long i = 0; i < MAX_MC_PLAYERS; i++) {
		const MC2Player& p = MPlayer->playerInfo[i];
		if (IsHumanPlayer(p))
			fprintf(stderr, "[stats] player %ld kills %d losses %d dealt %ld taken %ld ping %ld\n", i, p.kills,
				p.losses, matchstats::DamageDealt(i), matchstats::DamageTaken(i), MPlayer->playerPingMs(i));
	}
}
