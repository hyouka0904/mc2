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
// `masterId` is the weapon's component (-1: none known); a weapon-class mod
// (M6 R5) changes only its class's weapons.
long ShotAmmo(uint32_t unit, long amount, long masterId = -1);

// A weapon's range, heat, the chance to hit, with the unit's modifiers.
float WeaponRange(uint32_t unit, float range, long masterId = -1);
float WeaponHeat(uint32_t unit, float heat, long masterId = -1);
float HitChance(uint32_t unit, float chance, long masterId = -1);

// Damage a shot does, with the attacker's modifier (host only).
float DamageDealt(uint32_t attacker, float damage, long masterId = -1);

// The weapon class of a component (coop::WeaponClass), -1 for none.
int WeaponClassOf(long masterId);

// The shot a unit takes, with its damage-taken modifier. Returns `shot`
// or `scratch` holding the scaled copy.
// The host also starts what the attacker's weapon-class mod does on a hit
// (M6 R5: splash, mark, burn, ion, jam); splash hits go out at the next
// UpdateUnitEffects.
_WeaponShotInfo* DamageTaken(uint32_t unit, _WeaponShotInfo* shot, _WeaponShotInfo& scratch);

// The weapon list marks weapons low on ammo (new modes have resupply).
bool ShowsLowAmmo();

// The mission being loaded from the room is a map made for the room's
// mode, so it brings its own enemy force (coopmission.h).
bool MapBringsEnemies(FitIniFile* missionFile);

} // namespace coop
