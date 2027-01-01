//***************************************************************************
// Pixel icons of the hold-Tab stats panel (F12) and the co-op results
// screen: 11 x 11 cells, one colour, drawn as rectangles unless a picture
// replaces them (gui/uiskin.h).
//***************************************************************************

#ifndef STATSICONS_H
#define STATSICONS_H

#include "gameos.hpp"

enum StatIcon {
	STAT_ICON_KILL,			// every enemy unit destroyed
	STAT_ICON_MECH_KILL,	// the BattleMechs among them (a Mad Cat)
	STAT_ICON_LOSS,
	STAT_ICON_DEALT,
	STAT_ICON_TAKEN,		// a shield cracked from top to bottom
	STAT_ICON_COUNT
};

const long kStatIconCells = 11;
const DWORD kStatIconColor = 0xffffa020;	// every icon orange

// x/y: top left; px: screen pixels per cell
void DrawStatIcon (StatIcon icon, long x, long y, long px, DWORD color = kStatIconColor);

// Three bars of the ping column in the same 11 x 11 cell
void DrawPingBars (long x, long y, long px, long bars, DWORD color);

#endif
