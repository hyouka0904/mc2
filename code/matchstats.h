//***************************************************************************
// Match stats (F12): damage each commander dealt and took this mission, for
// the hold-Tab stats panel. The host (or the single-player game) counts the
// hits; LAN clients get the totals in every mover update.
//***************************************************************************

#ifndef MATCHSTATS_H
#define MATCHSTATS_H

class GameObject;

namespace matchstats {

const long kMaxCommanders = 8;

// New mission: everything back to zero.
void Reset (void);

// A hit that damages target, fired by the object with attackerWID. Counts
// only where the hit is decided (single player or LAN host).
void NoteHit (GameObject* target, long attackerWID, float damage);

long DamageDealt (long commanderId);
long DamageTaken (long commanderId);

// LAN client: the totals the host sent.
void SetFromHost (long commanderId, long dealt, long taken);

} // namespace matchstats

#endif
