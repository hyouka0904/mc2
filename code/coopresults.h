//***************************************************************************
// The results screen of the new LAN modes: a banner with the outcome and a
// card per player with an award and their numbers. It draws over the
// original stats screen (MPStats), which keeps its frame, chat and Close.
//***************************************************************************

#ifndef COOPRESULTS_H
#define COOPRESULTS_H

namespace coopresults {

// Does the stats screen show these results (a game of a new LAN mode)?
bool Shown (void);

// MPStats::begin: keep the mission time and work out the awards (logged as
// "[results] ...").
void Begin (void);

// In the stats screen's 800 x 600 space
void Render (void);

}

#endif
