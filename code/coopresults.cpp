//***************************************************************************
// Results screen of the new LAN modes; see coopresults.h.
//***************************************************************************

#include "coopresults.h"
#include "mclib.h"
#include "afont.h"
#include "matchstats.h"
#include "mission.h"
#include "multplyr.h"
#include "statsicons.h"
#include "coop/coopmission.h"
#include "coop/run_game.h"
#include "../res/resource.h"
#include "gos_env.h"
#include "uiskin.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern float scenarioTime;

namespace coopresults {
namespace {

enum Award {
	AWARD_KILLS, AWARD_MECH_KILLS, AWARD_DEALT, AWARD_TAKEN, AWARD_SURVIVOR, AWARD_WINGMAN, AWARD_COUNT
};
const long kAwardTitle[AWARD_COUNT] = { IDS_AWARD_KILLS, IDS_AWARD_MECH_KILLS, IDS_AWARD_DEALT,
	IDS_AWARD_TAKEN, IDS_AWARD_SURVIVOR, IDS_AWARD_WINGMAN };
const long kAwardLine[AWARD_COUNT] = { IDS_AWARD_KILLS_LINE, IDS_AWARD_MECH_KILLS_LINE, IDS_AWARD_DEALT_LINE,
	IDS_AWARD_TAKEN_LINE, IDS_AWARD_SURVIVOR_LINE, IDS_AWARD_WINGMAN_LINE };
const StatIcon kAwardIcon[AWARD_COUNT] = { STAT_ICON_KILL, STAT_ICON_MECH_KILL, STAT_ICON_DEALT,
	STAT_ICON_TAKEN, STAT_ICON_LOSS, STAT_ICON_KILL };
const char* const kAwardName[AWARD_COUNT] = { "kills", "mech_kills", "dealt", "taken", "survivor", "wingman" };

enum Stat { STAT_KILLS, STAT_MECH_KILLS, STAT_LOSSES, STAT_DEALT, STAT_TAKEN, STAT_COUNT };

struct Card {
	long cid;
	long value[STAT_COUNT];
	Award award;
};

Card cards[MAX_MC_PLAYERS];
long numCards = 0;
float missionSeconds = 0.0f;

// Made once and kept: a static aFont would be freed after the font system
// at exit.
aFont* fonts = nullptr;
#define fontTitle (fonts[0])
#define fontLarge (fonts[1])
#define fontMedium (fonts[2])
#define fontSmall (fonts[3])

void Fill (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, color);
}

void Text (aFont& font, const char* s, long x, long y, long w, DWORD color, int align) {
	font.render(s, x, y, w, (long)font.height() + 2, color, false, align);
}

void TextId (aFont& font, long id, long x, long y, long w, DWORD color, int align) {
	char buf[256];
	cLoadString(id, buf, sizeof(buf));
	Text(font, buf, x, y, w, color, align);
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

void Fonts (void) {
	if (fonts)
		return;
	fonts = new aFont[4];
	fontTitle.init(IDS_MR_TITLE_FONT);					// AgencyFB 20
	fontLarge.init(IDS_MP_STATS_HEADER_FONT);			// AgencyFB 17
	fontMedium.init(IDS_MP_PREFS_PLAYER_NAME_FONT);	// AgencyFB 14
	fontSmall.init(IDS_PILOTPROMOTION_SMALL);			// AgencyFB 11
}

// Each award goes to one player: in this order, to the best of those still
// without one (a tie goes to the lower commander id); a number that is 0
// wins nothing. Survivor: the fewest losses. The rest fought for the team.
void GiveAwards (void) {
	bool given[MAX_MC_PLAYERS] = {};
	for (long c = 0; c < numCards; c++)
		cards[c].award = AWARD_WINGMAN;
	static const Stat kMost[4] = { STAT_KILLS, STAT_MECH_KILLS, STAT_DEALT, STAT_TAKEN };
	for (long a = 0; a < 4; a++) {
		long best = -1;
		for (long c = 0; c < numCards; c++)
			if (!given[c] && (cards[c].value[kMost[a]] > 0) &&
				((best < 0) || (cards[c].value[kMost[a]] > cards[best].value[kMost[a]])))
				best = c;
		if (best >= 0) {
			cards[best].award = (Award)a;
			given[best] = true;
		}
	}
	long best = -1;
	for (long c = 0; c < numCards; c++)
		if (!given[c] && ((best < 0) || (cards[c].value[STAT_LOSSES] < cards[best].value[STAT_LOSSES])))
			best = c;
	// fewest losses only means something next to someone who lost more
	if (best >= 0) {
		bool fewer = false;
		for (long c = 0; c < numCards; c++)
			fewer = fewer || (cards[c].value[STAT_LOSSES] > cards[best].value[STAT_LOSSES]);
		if (fewer)
			cards[best].award = AWARD_SURVIVOR;
	}
}

void ModeLine (char* out, size_t size) {
	char mode[128];
	cLoadString(coop::ModeHeading(MPlayer->missionSettings.gameMode, 0), mode, sizeof(mode));
	snprintf(out, size, "%s  -  %s", mode, MPlayer->missionSettings.name);
}

} // namespace

bool Shown (void) {
	return(MPlayer && IsNewGameMode(MPlayer->missionSettings));
}

void Begin (void) {
	missionSeconds = scenarioTime;
	numCards = 0;
	for (long t = 0; t < MAX_TEAMS; t++)
		for (long i = 0; i < MAX_MC_PLAYERS; i++) {
			const MC2Player& p = MPlayer->playerInfo[i];
			if (!IsHumanPlayer(p) || (p.team != t))
				continue;
			Card& c = cards[numCards++];
			c.cid = i;
			c.value[STAT_KILLS] = p.kills;
			c.value[STAT_MECH_KILLS] = p.mechKills;
			c.value[STAT_LOSSES] = p.losses;
			c.value[STAT_DEALT] = matchstats::DamageDealt(i);
			c.value[STAT_TAKEN] = matchstats::DamageTaken(i);
		}
	// tests: more players than the machines in the test, to see the layout
	// of five to eight cards; the copies get different numbers
	if (const char* env = gos_Env(GosEnv::RESULTS_TEST_PLAYERS)) {
		const long want = atol(env);
		for (long c = numCards; (c < want) && (c < MAX_MC_PLAYERS) && numCards; c++) {
			cards[c] = cards[c % numCards];
			for (long k = 0; k < STAT_COUNT; k++)
				cards[c].value[k] = cards[c].value[k] * (c + 1) + c * (k + 1);
		}
		if ((want > numCards) && numCards)
			numCards = (want < MAX_MC_PLAYERS) ? want : MAX_MC_PLAYERS;
	}
	GiveAwards();
	const coop::CoopResult& result = coop::LastCoopResult();
	fprintf(stderr, "[results] shown: %s, %ld players\n", result.valid ? (result.success ? "success" : "failed")
		: ((MPlayer->commanderID >= 0) && MPlayer->playerInfo[MPlayer->commanderID].winner ? "won" : "lost"), numCards);
	for (long c = 0; c < numCards; c++)
		fprintf(stderr, "[results] player %ld kills %ld mech kills %ld losses %ld dealt %ld taken %ld award %s\n",
			cards[c].cid, cards[c].value[STAT_KILLS], cards[c].value[STAT_MECH_KILLS], cards[c].value[STAT_LOSSES],
			cards[c].value[STAT_DEALT], cards[c].value[STAT_TAKEN], kAwardName[cards[c].award]);
}

void Render (void) {
	Fonts();
	// a co-op map's objectives; other maps only have who won
	const coop::CoopResult& result = coop::LastCoopResult();
	const bool success = result.valid ? result.success
		: ((MPlayer->commanderID >= 0) && MPlayer->playerInfo[MPlayer->commanderID].winner);
	char buf[256];

	// Over the original screen: its title box, player list and map panel
	Fill(16, 4, 410, 31, 0xff000000);
	TextId(fontLarge, IDS_RESULTS_TITLE, 24, 10, 390, 0xffff9628, 0);
	Fill(16, 96, 768, 371, 0xff040608);
	Fill(500, 380, 284, 90, 0xff040608);
	uiskin::Draw(uiskin::RESULTS_PANEL, GUI_RECT{ 16, 96, 784, 467 });

	// Banner: outcome, mode and map, then the mission's numbers
	const uiskin::Element banner = success ? uiskin::RESULTS_WON : uiskin::RESULTS_LOST;
	const DWORD bannerLine = success ? 0xff5ac85a : 0xffd04a3a;
	uiskin::Draw(banner, GUI_RECT{ 16, 96, 784, 150 });
	Fill(16, 150, 768, 2, bannerLine);
	TextId(fontTitle, success ? IDS_RESULTS_SUCCESS : IDS_RESULTS_FAILED, 30, 102, 280,
		uiskin::TextColor(banner), 0);
	ModeLine(buf, sizeof(buf));
	Text(fontSmall, buf, 32, 132, 280, 0xffbed2dc, 0);

	long teamKills = 0, teamMechKills = 0;
	for (long c = 0; c < numCards; c++) {
		teamKills += cards[c].value[STAT_KILLS];
		teamMechKills += cards[c].value[STAT_MECH_KILLS];
	}
	const int s = (int)(missionSeconds < 0.0f ? 0.0f : missionSeconds);
	char values[5][32];
	if (result.valid) {
		snprintf(values[0], sizeof(values[0]), "%d / %d", result.primaryDone, result.primaryTotal);
		snprintf(values[1], sizeof(values[1]), "%d / %d", result.optionalDone, result.optionalTotal);
	}
	else {
		strcpy(values[0], "-");
		strcpy(values[1], "-");
	}
	snprintf(values[2], sizeof(values[2]), "%02d:%02d", (s / 60) % 1000, s % 60);
	FormatNumber(teamKills, values[3], sizeof(values[3]));
	FormatNumber(teamMechKills, values[4], sizeof(values[4]));
	static const long kHeads[5] = { IDS_RESULTS_PRIMARY, IDS_RESULTS_OPTIONAL, IDS_RESULTS_TIME,
		IDS_RESULTS_TEAM_KILLS, IDS_STATS_MECH_KILLS };
	for (long i = 0; i < 5; i++) {
		const long x = 320 + i * 92;
		TextId(fontSmall, kHeads[i], x, 104, 88, 0xff96aab9, 2);
		Text(fontLarge, values[i], x, 118, 88, 0xffebf0f5, 2);
	}

	// Cards: four in a row; five to eight players take two smaller rows
	if (!numCards)
		return;
	const bool twoRows = (numCards > 4);
	const long perRow = twoRows ? (numCards + 1) / 2 : numCards;
	const long gap = 8;
	const long cw = twoRows ? (768 - 16 - (perRow - 1) * gap) / perRow : 182;
	const long ch = twoRows ? 150 : 300;
	long best[STAT_COUNT] = {};
	long totalDealt = 0;
	for (long c = 0; c < numCards; c++) {
		for (long k = 0; k < STAT_COUNT; k++)
			best[k] = (cards[c].value[k] > best[k]) ? cards[c].value[k] : best[k];
		totalDealt += cards[c].value[STAT_DEALT];
	}
	static const long kStatLabel[STAT_COUNT] = { IDS_STATS_KILLS, IDS_STATS_MECH_KILLS, IDS_STATS_LOSSES,
		IDS_STATS_DEALT, IDS_STATS_TAKEN };
	static const StatIcon kStatIcon[STAT_COUNT] = { STAT_ICON_KILL, STAT_ICON_MECH_KILL, STAT_ICON_LOSS,
		STAT_ICON_DEALT, STAT_ICON_TAKEN };

	for (long c = 0; c < numCards; c++) {
		const Card& card = cards[c];
		const MC2Player& p = MPlayer->playerInfo[card.cid];
		const long row = c / perRow, col = c % perRow;
		const long inRow = (row == 0) ? perRow : numCards - perRow;
		const long rowW = inRow * cw + (inRow - 1) * gap;
		const long x = 16 + (768 - rowW) / 2 + col * (cw + gap);
		const long y = 160 + row * (ch + gap);
		const DWORD color = MPlayer->colors[p.baseColor[BASECOLOR_SELF]] | 0xff000000;
		const bool self = (card.cid == MPlayer->commanderID);

		uiskin::Draw(uiskin::RESULTS_CARD, GUI_RECT{ x, y, x + cw, y + ch });
		Fill(x, y, cw, 4, color);
		Text(fontMedium, p.name, x + 10, y + 10, cw - 20, self ? 0xffffe080 : uiskin::TextColor(uiskin::RESULTS_CARD), 0);

		// the award
		const long ay = y + (twoRows ? 30 : 38);
		const long ah = twoRows ? 34 : 50;
		uiskin::Draw(uiskin::RESULTS_AWARD, GUI_RECT{ x + 8, ay, x + cw - 8, ay + ah });
		const long ipx = twoRows ? 2 : 3;
		const long isz = kStatIconCells * ipx;
		DrawStatIcon(kAwardIcon[card.award], x + 15, ay + (ah - isz) / 2, ipx);
		const long tx = x + 22 + isz;
		TextId(twoRows ? fontMedium : fontLarge, kAwardTitle[card.award], tx, ay + (twoRows ? 2 : 6), x + cw - 12 - tx,
			uiskin::TextColor(uiskin::RESULTS_AWARD), 0);
		// small cards: the line only when it fits on one line (it would run
		// over the box)
		cLoadString(kAwardLine[card.award], buf, sizeof(buf));
		if (!twoRows || ((long)fontSmall.width(buf) <= x + cw - 12 - tx))
			Text(fontSmall, buf, tx, ay + (twoRows ? 19 : 29), x + cw - 12 - tx, 0xffd2be96, 0);

		// the numbers: five rows; two rows of cards show them two per line
		const long sy = ay + ah + 10;
		for (long k = 0; k < STAT_COUNT; k++) {
			const bool top = (k != STAT_LOSSES) && (card.value[k] > 0) && (card.value[k] == best[k]);
			FormatNumber(card.value[k], buf, sizeof(buf));
			if (!twoRows) {
				const long ry = sy + k * 30;
				const uiskin::Element line = (k % 2) ? uiskin::RESULTS_ROW_ODD : uiskin::RESULTS_ROW;
				uiskin::Draw(line, GUI_RECT{ x + 8, ry, x + cw - 8, ry + 28 });
				DrawStatIcon(kStatIcon[k], x + 14, ry + 9, 1);
				TextId(fontSmall, kStatLabel[k], x + 32, ry + 8, 80, uiskin::TextColor(line), 0);
				Text(fontMedium, buf, x + 96, ry + 6, cw - 108,
					top ? 0xffffd250 : uiskin::TextColor(uiskin::RESULTS_CARD), 1);
			}
			else {
				const long half = (cw - 16) / 2;
				const long rx = x + 8 + (k % 2) * half, ry = sy + (k / 2) * 18;
				DrawStatIcon(kStatIcon[k], rx, ry + 3, 1);
				Text(fontSmall, buf, rx + 14, ry + 2, half - 18,
					top ? 0xffffd250 : uiskin::TextColor(uiskin::RESULTS_CARD), 0);
			}
		}
		if (!twoRows) {
			// share of the team's damage
			const long by = sy + STAT_COUNT * 30 + 6;
			const long pct = totalDealt ? (card.value[STAT_DEALT] * 100 + totalDealt / 2) / totalDealt : 0;
			char fmt[64];
			cLoadString(IDS_RESULTS_SHARE, fmt, sizeof(fmt));
			snprintf(buf, sizeof(buf), fmt, (int)pct);
			Text(fontSmall, buf, x + 10, by, cw - 20, 0xff96aab9, 0);
			uiskin::Draw(uiskin::SHARE_BAR, GUI_RECT{ x + 10, by + 17, x + cw - 10, by + 22 });
			uiskin::Draw(uiskin::BAR_FILL, GUI_RECT{ x + 10, by + 17, x + 10 + (cw - 20) * pct / 100, by + 22 }, color);
		}
	}
}

} // namespace coopresults
