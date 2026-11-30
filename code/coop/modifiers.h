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
long AmmoUse(uint32_t unit, long amount);

// For the game's hooks: 1.0 without touching the table while nothing is active.
inline float UnitScale(uint32_t unit, Stat stat) { return Active() ? Multiplier(unit, stat) : 1.0f; }

} // namespace coop
