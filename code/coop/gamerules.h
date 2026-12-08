// SPDX-License-Identifier: GPL-3.0-only
// The one interface the original game code asks about the new LAN modes'
// rules (co-op and later modes). Each call is the game's own value when the
// room plays a classic mode or no unit has modifiers, so the original files
// call these unconditionally and keep no mode checks of their own.
#pragma once

#include <cstdint>

class FitIniFile;
struct _WeaponShotInfo;

namespace coop {

// The room plays a new LAN mode (MissionSettings.gameMode != 0).
bool NewModeRoom();

// Rounds a shot of `amount` takes from the unit. 0 on a client in a new
// mode: the host's ammo is the truth there and comes in the ammo update.
long ShotAmmo(uint32_t unit, long amount);

// A weapon's range, heat, the chance to hit, with the unit's modifiers.
float WeaponRange(uint32_t unit, float range);
float WeaponHeat(uint32_t unit, float heat);
float HitChance(uint32_t unit, float chance);

// Damage a shot does, with the attacker's modifier (host only).
float DamageDealt(uint32_t attacker, float damage);

// The shot a unit takes, with its damage-taken modifier. Returns `shot`
// or `scratch` holding the scaled copy.
_WeaponShotInfo* DamageTaken(uint32_t unit, _WeaponShotInfo* shot, _WeaponShotInfo& scratch);

// The weapon list marks weapons low on ammo (new modes have resupply).
bool ShowsLowAmmo();

// The mission being loaded from the room is a map made for the room's
// mode, so it brings its own enemy force (coopmission.h).
bool MapBringsEnemies(FitIniFile* missionFile);

} // namespace coop
