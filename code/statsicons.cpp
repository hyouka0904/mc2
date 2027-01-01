//***************************************************************************
// Pixel icons of the stats panel and the co-op results screen; see
// statsicons.h.
//***************************************************************************

#include "statsicons.h"
#include "mclib.h"
#include "uiskin.h"

namespace {

// 'x' = lit
const char* const kIcons[STAT_ICON_COUNT][kStatIconCells] = {
	{	// kill: a burst
		"x....x....x", ".x...x...x.", "..x.xxx.x..", "...xx.xx...", "..xx...xx..", "xxx.....xxx",
		"..xx...xx..", "...xx.xx...", "..x.xxx.x..", ".x...x...x.", "x....x....x" },
	{	// mech kill: a Mad Cat (missile racks on the shoulders) from the front
		"xxx.....xxx", "x.x.....x.x", "xxx.xxx.xxx", "...xx.xx...", "xx.xxxxx.xx", "x...xxx...x",
		"x..xx.xx..x", "..xx...xx..", "...xx.xx...", "..xx...xx..", ".xxx...xxx." },
	{	// loss: a skull
		"...........", "...xxxxx...", "..xxxxxxx..", ".xxxxxxxxx.", ".x..xxx..x.", ".x..xxx..x.",
		".xxxx.xxxx.", "..xxxxxxx..", "...x.x.x...", "...xxxxx...", "..........." },
	{	// damage dealt: a crosshair
		".....x.....", "...xxxxx...", "..x..x..x..", ".x...x...x.", ".x.......x.", "xxxx...xxxx",
		".x.......x.", ".x...x...x.", "..x..x..x..", "...xxxxx...", ".....x....." },
	{	// damage taken: a shield split from the top edge to the point
		"xxxxx.xxxxx", "xxxxx.xxxxx", "xxxx..xxxxx", "xxxx.xxxxxx", "xxxx..xxxxx", ".xxxx.xxxx.",
		".xxxx..xxx.", "..xxxx.xx..", "..xxx..xx..", "...xx.xx...", "....x.x...." },
};

void Fill (long x, long y, long w, long h, DWORD color) {
	GUI_RECT r = { x, y, x + w, y + h };
	drawRect(r, color);
}

} // namespace

void DrawStatIcon (StatIcon icon, long x, long y, long px, DWORD color) {
	if ((icon < 0) || (icon >= STAT_ICON_COUNT))
		return;
	static const uiskin::Element kPictures[STAT_ICON_COUNT] = { uiskin::ICON_KILLS, uiskin::ICON_MECH_KILLS,
		uiskin::ICON_LOSSES, uiskin::ICON_DAMAGE_DEALT, uiskin::ICON_DAMAGE_TAKEN };
	if (uiskin::DrawPicture(kPictures[icon], GUI_RECT{ x, y, x + kStatIconCells * px, y + kStatIconCells * px }, color))
		return;
	const char* const* rows = kIcons[icon];
	for (long r = 0; r < kStatIconCells; r++)
		for (long c = 0; c < kStatIconCells; c++)
			if (rows[r][c] == 'x')
				Fill(x + c * px, y + r * px, px, px, color);
}

void DrawPingBars (long x, long y, long px, long bars, DWORD color) {
	static const long kBarX[3] = { 2, 5, 8 };
	static const long kBarTop[3] = { 6, 3, 0 };
	for (long i = 0; i < 3; i++)
		Fill(x + kBarX[i] * px, y + kBarTop[i] * px, 2 * px, (10 - kBarTop[i]) * px,
			(i < bars) ? color : 0xff333333);
}
