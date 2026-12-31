// SPDX-License-Identifier: GPL-3.0-only
// When a support transport does what: a pure rule, so tests need no game.
// The animation is the clock, as in the original.
#ifndef SUPPORTFLIGHT_H
#define SUPPORTFLIGHT_H

namespace support {

enum Gesture { HOVERING = 0, LANDING = 1, LEAVING = 2 };	// the recovery team's Karnov

struct Flight {
	bool	recoveryTeam;	// a Karnov for a 'Mech, not the VTOL with a vehicle
	float	frame;			// of the animation
	long	gesture;		// Karnov: Gesture
	bool	inTransition;	// its animation still runs
	bool	delivered;		// vehicle dropped, or 'Mech recovered
	bool	mechLost;		// nothing left to recover
	bool	recoverTimeOver;	// it has hovered long enough
};

enum Step {
	FLY_ON,
	DROP_VEHICLE,
	START_RECOVERY,		// the Karnov is over the 'Mech
	RECOVER_MECH,
	FLY_AWAY,			// the Karnov's work is over
	GONE
};

const float VTOL_DROP_FRAME = 145.0f;
const float VTOL_GONE_FRAME = 300.0f;

inline Step NextStep (const Flight& f)
{
	if (!f.recoveryTeam) {
		if (!f.delivered && (f.frame >= VTOL_DROP_FRAME))
			return DROP_VEHICLE;
		return (f.frame >= VTOL_GONE_FRAME) ? GONE : FLY_ON;
	}
	if ((f.gesture == HOVERING) && !f.delivered && !f.mechLost)
		return f.recoverTimeOver ? RECOVER_MECH : FLY_ON;
	if (f.inTransition)
		return FLY_ON;
	switch (f.gesture) {
		case LANDING:	return START_RECOVERY;
		case HOVERING:	return FLY_AWAY;
		case LEAVING:	return GONE;
	}
	return FLY_ON;
}

} // namespace support

#endif
