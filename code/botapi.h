// SPDX-License-Identifier: GPL-3.0-only
#ifndef BOTAPI_H
#define BOTAPI_H

// Hands GameOS the functions that read the game for a bot (-bot-port,
// proto/mc2api.proto, code/botapi.cpp).
void BotApiRegister();

// A mission ended with this result (mis_PLAYER_*): the bot sees it at once.
void BotApiMissionEnded(long result);

#endif
