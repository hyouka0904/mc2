// SPDX-License-Identifier: GPL-3.0-only
#include "modifiers.h"

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

namespace coop {

namespace {

struct UnitState {
	Modifiers		base;
	bool			hasBase = false;
	StatusEffect	effects[kMaxEffectsPerUnit];
	int				numEffects = 0;
	float			pendingDamage = 0.0f;	// damage over time not reported yet
};

std::unordered_map<uint32_t, UnitState> g_units;
std::unordered_map<uint32_t, float> g_ammoCarry;	// fractional rounds per unit

bool IsNeutral(const Modifiers& m)
{
	for (float v : m.value)
		if (v != 1.0f)
			return false;
	return true;
}

bool SameEffect(const StatusEffect& a, EffectKind kind, Stat stat, uint32_t source)
{
	return a.kind == kind && a.source == source && (a.kind != EFFECT_STAT || a.stat == stat);
}

void DropIfEmpty(std::unordered_map<uint32_t, UnitState>::iterator it)
{
	if (!it->second.hasBase && it->second.numEffects == 0)
		g_units.erase(it);
}

} // namespace

void SetModifiers(uint32_t unit, const Modifiers& m)
{
	if (IsNeutral(m)) {
		auto it = g_units.find(unit);
		if (it != g_units.end()) {
			it->second.base = Modifiers();
			it->second.hasBase = false;
			DropIfEmpty(it);
		}
		return;
	}
	UnitState& u = g_units[unit];
	u.base = m;
	u.hasBase = true;
}

void ScaleModifier(uint32_t unit, Stat stat, float factor)
{
	auto it = g_units.find(unit);
	Modifiers m = (it != g_units.end()) ? it->second.base : Modifiers();
	m.value[stat] *= factor;
	SetModifiers(unit, m);
}

bool AddEffect(uint32_t unit, const StatusEffect& e)
{
	if (e.kind >= EFFECT_KIND_COUNT || e.duration <= 0.0f)
		return false;
	UnitState& u = g_units[unit];
	for (int i = 0; i < u.numEffects; ++i) {
		StatusEffect& cur = u.effects[i];
		if (SameEffect(cur, e.kind, e.stat, e.source)) {
			cur.maxStacks = std::max<uint8_t>(1, e.maxStacks);
			if (cur.stacks < cur.maxStacks)
				cur.stacks++;
			cur.strength = e.strength;
			cur.duration = e.duration;
			cur.remaining = e.duration;
			return true;
		}
	}
	if (u.numEffects >= kMaxEffectsPerUnit) {
		DropIfEmpty(g_units.find(unit));
		return false;
	}
	StatusEffect& n = u.effects[u.numEffects++];
	n = e;
	n.maxStacks = std::max<uint8_t>(1, e.maxStacks);
	n.stacks = 1;
	n.remaining = e.duration;
	return true;
}

int EffectStacks(uint32_t unit, EffectKind kind, Stat stat, uint32_t source)
{
	auto it = g_units.find(unit);
	if (it == g_units.end())
		return 0;
	const UnitState& u = it->second;
	for (int i = 0; i < u.numEffects; ++i)
		if (SameEffect(u.effects[i], kind, stat, source))
			return u.effects[i].stacks;
	return 0;
}

void UpdateEffects(float dt, EffectDamageFn onDamage, void* user)
{
	if (dt <= 0.0f)
		return;
	// damage is reported after the loop: the callback may change effects
	std::vector<std::pair<uint32_t, float>> hits;
	for (auto it = g_units.begin(); it != g_units.end();) {
		UnitState& u = it->second;
		float damage = 0.0f;
		int kept = 0;
		for (int i = 0; i < u.numEffects; ++i) {
			StatusEffect& e = u.effects[i];
			const float step = std::min(dt, e.remaining);
			if (e.kind == EFFECT_DAMAGE_OVER_TIME)
				damage += e.strength * e.stacks * step;
			e.remaining -= dt;
			if (e.remaining > 0.0f)
				u.effects[kept++] = e;
		}
		u.numEffects = kept;
		const uint32_t unit = it->first;
		// Hits go out in whole 0.25 steps (the network's), at least one
		// point at a time; what is left is reported when the burning stops.
		u.pendingDamage += damage;
		bool burning = false;
		for (int i = 0; i < u.numEffects; ++i)
			burning = burning || (u.effects[i].kind == EFFECT_DAMAGE_OVER_TIME);
		if (u.pendingDamage >= 1.0f || (!burning && u.pendingDamage > 0.0f)) {
			const float report = (float)(long)(u.pendingDamage * 4.0f) * 0.25f;
			u.pendingDamage = burning ? u.pendingDamage - report : 0.0f;
			if (report > 0.0f)
				hits.emplace_back(unit, report);
		}
		if (!u.hasBase && u.numEffects == 0)
			it = g_units.erase(it);
		else
			++it;
	}
	if (onDamage)
		for (const auto& h : hits)
			onDamage(h.first, h.second, user);
}

float Multiplier(uint32_t unit, Stat stat)
{
	auto it = g_units.find(unit);
	if (it == g_units.end())
		return 1.0f;
	const UnitState& u = it->second;
	float m = u.base[stat];
	for (int i = 0; i < u.numEffects; ++i) {
		const StatusEffect& e = u.effects[i];
		switch (e.kind) {
		case EFFECT_SLOW:
			if (stat == STAT_SPEED)
				m *= std::max(0.0f, 1.0f - e.strength * e.stacks);
			break;
		case EFFECT_MARKED:
			if (stat == STAT_DAMAGE_TAKEN)
				m *= 1.0f + e.strength * e.stacks;
			break;
		case EFFECT_STAT:
			if (stat == e.stat)
				for (int s = 0; s < e.stacks; ++s)
					m *= e.strength;
			break;
		default:
			break;
		}
	}
	return m;
}

bool Active()
{
	return !g_units.empty();
}

void RemoveUnit(uint32_t unit)
{
	g_units.erase(unit);
	g_ammoCarry.erase(unit);
}

void ResetModifiers()
{
	g_units.clear();
	g_ammoCarry.clear();
}

float ScaleDamage(float damage, float factor)
{
	float d = damage * factor;
	if (!(d > 0.0f))
		return 0.0f;
	if (d > 255.0f)
		d = 255.0f;
	return (float)(long)(d * 4.0f) * 0.25f;
}

long AmmoUse(uint32_t unit, long amount)
{
	const float m = Multiplier(unit, STAT_AMMO);
	if (m == 1.0f || amount <= 0)
		return amount;
	float& carry = g_ammoCarry[unit];
	const float want = amount * std::max(0.0f, m) + carry;
	const long use = (long)want;
	carry = want - (float)use;
	return use;
}

} // namespace coop
