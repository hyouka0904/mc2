// SPDX-License-Identifier: GPL-3.0-only
// F14: what a player needs to come back to a running LAN game after losing
// the connection or restarting the game: the host's address, the player's
// commander slot and the token the host gave for it. Kept in memory and in
// the user folder (rejoin.cfg), from the mission start until the game is
// over for that player (the results screen, or the player said no).
#pragma once

namespace mprejoin {

struct Ticket {
	unsigned int	token = 0;
	int				commanderID = -1;
	char			address[16] = {};
	char			sessionName[80] = {};
	long long		savedAt = 0;		// seconds since 1970
};

// A ticket no older than kMaxAgeSeconds: true and *out filled.
bool Load(Ticket* out);
void Save(const Ticket& ticket);
void Forget();

constexpr long long kMaxAgeSeconds = 3 * 60 * 60;

} // namespace mprejoin
