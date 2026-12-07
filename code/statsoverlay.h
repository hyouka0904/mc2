//***************************************************************************
// Hold-Tab match stats panel (F12): kills, losses, damage dealt and taken,
// ping. LAN games list every player by team; single player shows yourself.
//***************************************************************************

#ifndef STATSOVERLAY_H
#define STATSOVERLAY_H

class aFont;

void DrawMatchStatsOverlay (aFont& font);

// "[stats] panel shown" and each commander's numbers, to stderr (tests).
void LogMatchStats (void);

#endif
