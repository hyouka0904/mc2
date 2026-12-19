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
#include "coop/run_game.h"
#include "objmgr.h"
#include "team.h"
#include "statsicons.h"
#include "../res/resource.h"
#include <cstdio>
#include <cstring>

namespace {

const DWORD kPanelColor = 0xa0080c10;	// semi-transparent
const DWORD kBorderColor = 0x60a0c8e6;
const DWORD kTextColor = 0xffe8e8e8;
const DWORD kDimColor = 0xff7a7a7a;
const DWORD kSelfColor = 0xffffe080;
const DWORD kSelfRowColor = 0x2effd040;
const DWORD kHeaderColor = 0xffcfe3f3;

void Fill (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, color);
}

// Player colours (MPlayer->colors), as the room and the results screen draw
// them.
void FillPlayerColor (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, color | 0xff000000);
}

DWORD PingColor (long ms) {
	if (ms < 60)
		return(0xff5be05b);
	return((ms <= 150) ? 0xffffd040 : 0xffff5040);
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
		cLoadString(coop::ModeHeading(MPlayer->missionSettings.gameMode, 0), mode, sizeof(mode));
	else if ((MPlayer->missionSettings.missionType >= 0) && (MPlayer->missionSettings.missionType < kMissionTypeNames))
		cLoadString(IDS_MP_LM_TYPE0 + MPlayer->missionSettings.missionType, mode, sizeof(mode));
	else
		mode[0] = '\0';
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

// Single player: count the units, as the host does for LAN players: kills
// are enemy units destroyed, mech kills the BattleMechs among them, losses
// this commander's mechs.
void LocalKillsLosses (long& kills, long& mechKills, long& losses) {
	kills = mechKills = losses = 0;
	if (!ObjectManager || !Team::home || !Commander::home)
		return;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || !(m->isDestroyed() || m->isDisabled()))
			continue;
		const bool mech = (m->getObjectClass() == BATTLEMECH);
		if (m->getCommanderId() == Commander::home->getId()) {
			if (mech)
				losses++;
		}
		else if (m->getTeam() && Team::home->isEnemy(m->getTeam())) {
			kills++;
			if (mech)
				mechKills++;
		}
	}
}

const long kLabels[5] = { IDS_STATS_KILLS, IDS_STATS_MECH_KILLS, IDS_STATS_LOSSES, IDS_STATS_DEALT, IDS_STATS_TAKEN };
const StatIcon kIcons[5] = { STAT_ICON_KILL, STAT_ICON_MECH_KILL, STAT_ICON_LOSS, STAT_ICON_DEALT, STAT_ICON_TAKEN };

// Icon cell size: the icons stay smaller than the panel's other parts.
long IconPx (void) {
	return((Environment.screenHeight >= 900) ? 2 : 1);
}

void DrawSinglePlayer (aFont& font) {
	const long sw = Environment.screenWidth;
	const long sh = Environment.screenHeight;
	const long px = (sh >= 900) ? 4 : 3;
	const long ipx = IconPx();
	const long icon = kStatIconCells * ipx;
	const long pad = 4 * px;
	const long fh = (long)font.height();
	char buf[128];
	long colW = 26 * px;
	for (long i = 0; i < 5; i++) {
		cLoadString(kLabels[i], buf, sizeof(buf));
		const long lw = (long)font.width(buf) + 4 * px;
		colW = (lw > colW) ? lw : colW;
	}
	const long w = 5 * colW + 2 * pad;
	const long h = pad + fh + pad + icon + pad + fh + pad / 2 + fh + pad;
	const long x = (sw - w) / 2;
	const long y = sh / 5;
	Fill(x, y, w, h, kPanelColor);
	drawEmptyRect(GUI_RECT{ x, y, x + w, y + h }, kBorderColor, kBorderColor);

	TimeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 1);

	long kills, mechKills, losses;
	LocalKillsLosses(kills, mechKills, losses);
	const long cid = Commander::home ? Commander::home->getId() : 0;
	const long values[5] = { kills, mechKills, losses, matchstats::DamageDealt(cid), matchstats::DamageTaken(cid) };
	const long iconY = y + pad + fh + pad;
	for (long i = 0; i < 5; i++) {
		const long cx = x + pad + i * colW;
		DrawStatIcon(kIcons[i], cx + (colW - icon) / 2, iconY, ipx);
		FormatNumber(values[i], buf, sizeof(buf));
		Text(font, buf, cx, iconY + icon + pad, colW, kTextColor, 2);
		cLoadString(kLabels[i], buf, sizeof(buf));
		Text(font, buf, cx, iconY + icon + pad + fh + pad / 2, colW, kHeaderColor, 2);
	}
}

void DrawMultiplayer (aFont& font) {
	const long sw = Environment.screenWidth;
	const long sh = Environment.screenHeight;
	const long px = (sh >= 900) ? 3 : 2;
	const long ipx = IconPx();
	const long icon = kStatIconCells * ipx;
	const long fh = (long)font.height();
	const long rowH = fh + 3 * px;
	const long pad = 5 * px;
	const long w = (sw * 4 / 5 < 310 * px) ? sw * 4 / 5 : 310 * px;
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
	// title, icons and their labels (up to two lines), then a line per team and per player
	const long headH = icon + px + 2 * fh + 2 * px;
	const long h = pad + rowH + headH + numTeams * rowH + numRows * rowH + pad;
	Fill(x, y, w, h, kPanelColor);
	drawEmptyRect(GUI_RECT{ x, y, x + w, y + h }, kBorderColor, kBorderColor);

	char buf[160];
	ModeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 0);
	TimeText(buf, sizeof(buf));
	Text(font, buf, x + pad, y + pad, w - 2 * pad, kHeaderColor, 1);

	// Columns: name takes 28%, the six numbers share the rest.
	const long inner = w - 2 * pad;
	const long nameW = inner * 28 / 100;
	const long colW = (inner - nameW) / 6;
	long colX[6];
	for (long c = 0; c < 6; c++)
		colX[c] = x + pad + nameW + c * colW;
	long cy = y + pad + rowH;
	for (long c = 0; c < 5; c++) {
		DrawStatIcon(kIcons[c], colX[c] + (colW - icon) / 2, cy, ipx);
		cLoadString(kLabels[c], buf, sizeof(buf));
		Text(font, buf, colX[c], cy + icon + px, colW, kDimColor, 2);
	}
	DrawPingBars(colX[5] + (colW - icon) / 2, cy, ipx, 3, kStatIconColor);
	cLoadString(IDS_STATS_PING, buf, sizeof(buf));
	Text(font, buf, colX[5], cy + icon + px, colW, kDimColor, 2);
	cy += headH;

	long row = 0;
	for (long t = 0; t < MAX_TEAMS; t++) {
		long teamKills = 0, teamMechKills = 0, first = -1;
		for (long r = row; r < numRows; r++) {
			const MC2Player& p = MPlayer->playerInfo[order[r]];
			if (p.team != t)
				break;
			if (first < 0)
				first = order[r];
			teamKills += p.kills;
			teamMechKills += p.mechKills;
		}
		if (first < 0)
			continue;
		const DWORD teamColor = MPlayer->colors[MPlayer->playerInfo[first].baseColor[BASECOLOR_TEAM]];
		char fmt[64];
		cLoadString(IDS_STATS_TEAM, fmt, sizeof(fmt));
		snprintf(buf, sizeof(buf), fmt, (int)(t + 1), (int)teamKills, (int)teamMechKills);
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
			const long values[5] = { p.kills, p.mechKills, p.losses, matchstats::DamageDealt(cid), matchstats::DamageTaken(cid) };
			for (long c = 0; c < 5; c++) {
				FormatNumber(values[c], buf, sizeof(buf));
				Text(font, buf, colX[c], ty, colW, color, 2);
			}
			if (!p.leftSession) {
				const long ms = MPlayer->playerPingMs(cid);
				const long bars = (ms < 60) ? 3 : ((ms <= 150) ? 2 : 1);
				DrawPingBars(colX[5] + px, cy + (rowH - icon) / 2, ipx, bars, PingColor(ms));
				snprintf(buf, sizeof(buf), "%ld", ms);
				Text(font, buf, colX[5] + icon + 3 * px, ty, colW - icon - 3 * px, color, 0);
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
		long kills, mechKills, losses;
		LocalKillsLosses(kills, mechKills, losses);
		const long cid = Commander::home ? Commander::home->getId() : 0;
		fprintf(stderr, "[stats] self kills %ld mech kills %ld losses %ld dealt %ld taken %ld\n", kills, mechKills, losses,
			matchstats::DamageDealt(cid), matchstats::DamageTaken(cid));
		return;
	}
	for (long i = 0; i < MAX_MC_PLAYERS; i++) {
		const MC2Player& p = MPlayer->playerInfo[i];
		if (IsHumanPlayer(p))
			fprintf(stderr, "[stats] player %ld kills %d mech kills %d losses %d dealt %ld taken %ld ping %ld\n", i, p.kills,
				p.mechKills, p.losses, matchstats::DamageDealt(i), matchstats::DamageTaken(i), MPlayer->playerPingMs(i));
	}
}
