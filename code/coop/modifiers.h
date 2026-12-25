// SPDX-License-Identifier: GPL-3.0-only
// Per-unit stat multipliers and timed, stacking status effects for the new
// LAN modes (ROADMAP M2 S4). Synergies, mods, curses and blessings (M6) are
// built on these.
//
// Every multiplier defaults to 1.0. While no unit has modifiers or effects
// (always so in the campaign, skirmish and the original multiplayer game)
// Active() is false and the game's hooks skip the arithmetic altogether, so
// those games compute exactly what they did before.
//
// The host decides: modifiers and effects are only changed on the host (or
// in a single-player game), and their results (damage, speed, ammo) travel
// through the normal unit sync.
//
// No engine dependency: units are plain ids (the mover's watch id), so the
// unit test compiles this file alone.
#pragma once

#include <cstdint>

namespace coop {

enum Stat {
	STAT_DAMAGE_DEALT = 0,	// damage of the unit's weapon shots
	STAT_DAMAGE_TAKEN,		// damage of hits on the unit
	STAT_ACCURACY,			// chance to hit
	STAT_RANGE,				// weapon ranges
	STAT_SPEED,				// top speed
	STAT_ARMOR,				// armor points
	STAT_HEAT,				// heat a weapon shot makes
	STAT_AMMO,				// ammo a shot uses (below 1 saves ammo)
	STAT_COUNT
};

struct Modifiers {
	float value[STAT_COUNT];
	Modifiers() { for (float& v : value) v = 1.0f; }
	float operator[](Stat s) const { return value[s]; }
};

// Status effect kinds. Each stack applies `strength` once.
enum EffectKind : uint8_t {
	EFFECT_DAMAGE_OVER_TIME = 0,	// strength = damage per second per stack
	EFFECT_SLOW,					// strength = speed fraction lost per stack
	EFFECT_MARKED,					// strength = extra damage taken per stack
	EFFECT_STAT,					// strength multiplies `stat` once per stack
	EFFECT_KIND_COUNT
};

struct StatusEffect {
	EffectKind	kind = EFFECT_STAT;
	Stat		stat = STAT_DAMAGE_DEALT;	// EFFECT_STAT only
	float		strength = 0.0f;
	float		duration = 0.0f;			// seconds; adding again refreshes it
	uint8_t		maxStacks = 1;
	uint32_t	source = 0;					// what applied it (synergy, mod, ...)
	// set by the registry
	uint8_t		stacks = 0;
	float		remaining = 0.0f;
};

const int kMaxEffectsPerUnit = 16;

// Base multipliers (from synergies, mods, ...) for a unit; 1.0 everywhere
// clears them.
void SetModifiers(uint32_t unit, const Modifiers& m);
void ScaleModifier(uint32_t unit, Stat stat, float factor);

// Adds a stack of an effect (same kind, stat and source = same effect): the
// stack count grows up to maxStacks and the duration starts again. Returns
// false when the unit already carries kMaxEffectsPerUnit other effects.
bool AddEffect(uint32_t unit, const StatusEffect& e);
int EffectStacks(uint32_t unit, EffectKind kind, Stat stat = STAT_DAMAGE_DEALT, uint32_t source = 0);

// Advances every effect by dt seconds and drops expired ones. onDamage gets
// each unit's damage over time in 0.25 steps, at least 1 point at a time
// (the rest when the effect ends); it may be null.
typedef void (*EffectDamageFn)(uint32_t unit, float damage, void* user);
void UpdateEffects(float dt, EffectDamageFn onDamage = nullptr, void* user = nullptr);

// The unit's final multiplier: base modifiers times its effects.
float Multiplier(uint32_t unit, Stat stat);

// M6 R5: weapon classes, from a weapon's (English, data) name.
enum WeaponClass {
	WEAPON_OTHER = -1,
	WEAPON_LASER = 0,		// lasers, ER, pulse and heavy lasers
	WEAPON_PPC,
	WEAPON_FLAMER,
	WEAPON_AUTOCANNON,		// autocannons and Ultras
	WEAPON_GAUSS,
	WEAPON_MACHINEGUN,
	WEAPON_LRM,				// LRMs and Swarm LRMs
	WEAPON_SRM,				// SRMs and Streak SRMs
	WEAPON_CLASS_COUNT
};
int WeaponClassOfName(const char* name);
const char* WeaponClassName(int weaponClass);		// "laser" ... (data files)

// What a weapon class's hits do besides their damage (host). Zero: nothing.
struct HitEffects {
	float	splash = 0.0f;			// this share of the damage hits other units near the target
	float	splashRadius = 0.0f;	// world units
	float	mark = 0.0f;			// the target takes this much more damage from everyone ...
	float	markSeconds = 0.0f;		// ... for this long
	float	burn = 0.0f;			// damage per second on the target ...
	float	burnSeconds = 0.0f;
	float	ion = 0.0f;				// seconds the target cannot hit anything
	float	selfJam = 0.0f;			// chance (0..1) that a shot leaves the shooter unable to hit ...
	float	selfJamSeconds = 0.0f;	// ... for this long
	bool	Any() const { return splash > 0.0f || mark > 0.0f || burn > 0.0f || ion > 0.0f || selfJam > 0.0f; }
};

// A unit's one weapon-class mod: its weapons of that class get `m` on top of
// the unit's multipliers, and their hits do `hit`.
void SetClassMod(uint32_t unit, int weaponClass, const Modifiers& m, const HitEffects& hit);
// The multiplier of one of the unit's weapons (weaponClass -1: not a weapon / unknown).
float ClassMultiplier(uint32_t unit, int weaponClass, Stat stat);
// The hit effects of the unit's weapons of that class, null for none.
const HitEffects* ClassHitEffects(uint32_t unit, int weaponClass);

// True when any unit has modifiers or effects.
bool Active();

// Forget one unit (destroyed, removed) or all (mission start and end).
void RemoveUnit(uint32_t unit);
void ResetModifiers();

} // namespace coop

namespace coop {

// A damage value scaled by `factor`, rounded down to the 0.25 steps the
// network sends and kept within 0..255 (WeaponShotInfo's range).
float ScaleDamage(float damage, float factor);

// Ammo a shot of `amount` takes from the unit with STAT_AMMO applied.
// Fractions carry over between shots, so 0.5 uses one round every other
// shot. Without a modifier this returns `amount`.
long AmmoUse(uint32_t unit, long amount, int weaponClass = WEAPON_OTHER);

// For the game's hooks: 1.0 without touching the table while nothing is active.
inline float UnitScale(uint32_t unit, Stat stat) { return Active() ? Multiplier(unit, stat) : 1.0f; }

} // namespace coop
