// SPDX-License-Identifier: GPL-3.0-only
// Stat multipliers and status effects of the new LAN modes (code/coop/modifiers.h).
#include "mc2test.h"
#include "modifiers.h"

#include <map>

using namespace coop;

TEST(no_modifiers_means_one_and_inactive)
{
	ResetModifiers();
	CHECK(!Active());
	for (int s = 0; s < STAT_COUNT; ++s)
		CHECK_EQ(Multiplier(7, (Stat)s), 1.0f);
}

TEST(base_modifiers_apply_and_clear)
{
	ResetModifiers();
	Modifiers m;
	m.value[STAT_DAMAGE_DEALT] = 1.5f;
	SetModifiers(3, m);
	CHECK(Active());
	CHECK_NEAR(Multiplier(3, STAT_DAMAGE_DEALT), 1.5f, 1e-6f);
	CHECK_EQ(Multiplier(3, STAT_SPEED), 1.0f);
	CHECK_EQ(Multiplier(4, STAT_DAMAGE_DEALT), 1.0f);
	ScaleModifier(3, STAT_DAMAGE_DEALT, 2.0f);
	CHECK_NEAR(Multiplier(3, STAT_DAMAGE_DEALT), 3.0f, 1e-6f);
	SetModifiers(3, Modifiers());
	CHECK(!Active());
}

TEST(effects_stack_refresh_and_expire)
{
	ResetModifiers();
	StatusEffect slow;
	slow.kind = EFFECT_SLOW;
	slow.strength = 0.2f;
	slow.duration = 3.0f;
	slow.maxStacks = 2;
	CHECK(AddEffect(1, slow));
	CHECK_NEAR(Multiplier(1, STAT_SPEED), 0.8f, 1e-6f);
	CHECK(AddEffect(1, slow));
	CHECK(AddEffect(1, slow));			// capped at 2 stacks
	CHECK_EQ(EffectStacks(1, EFFECT_SLOW), 2);
	CHECK_NEAR(Multiplier(1, STAT_SPEED), 0.6f, 1e-6f);
	UpdateEffects(2.0f);
	CHECK_EQ(EffectStacks(1, EFFECT_SLOW), 2);
	CHECK(AddEffect(1, slow));			// refreshes to 3 s
	UpdateEffects(2.5f);
	CHECK_EQ(EffectStacks(1, EFFECT_SLOW), 2);
	UpdateEffects(0.6f);
	CHECK_EQ(EffectStacks(1, EFFECT_SLOW), 0);
	CHECK(!Active());
}

TEST(different_sources_are_separate_effects)
{
	ResetModifiers();
	StatusEffect a;
	a.kind = EFFECT_STAT;
	a.stat = STAT_ACCURACY;
	a.strength = 1.1f;
	a.duration = 10.0f;
	a.source = 1;
	StatusEffect b = a;
	b.source = 2;
	b.strength = 0.5f;
	CHECK(AddEffect(9, a));
	CHECK(AddEffect(9, b));
	CHECK_NEAR(Multiplier(9, STAT_ACCURACY), 0.55f, 1e-6f);
	CHECK_EQ(EffectStacks(9, EFFECT_STAT, STAT_ACCURACY, 2), 1);
	RemoveUnit(9);
	CHECK(!Active());
}

TEST(marked_and_base_combine)
{
	ResetModifiers();
	Modifiers m;
	m.value[STAT_DAMAGE_TAKEN] = 0.5f;
	SetModifiers(2, m);
	StatusEffect mark;
	mark.kind = EFFECT_MARKED;
	mark.strength = 0.25f;
	mark.duration = 5.0f;
	mark.maxStacks = 4;
	AddEffect(2, mark);
	AddEffect(2, mark);
	CHECK_NEAR(Multiplier(2, STAT_DAMAGE_TAKEN), 0.75f, 1e-6f);
}

static void Collect(uint32_t unit, float damage, void* user)
{
	(*static_cast<std::map<uint32_t, float>*>(user))[unit] += damage;
}

TEST(damage_over_time_is_reported_per_step_and_stops)
{
	ResetModifiers();
	StatusEffect burn;
	burn.kind = EFFECT_DAMAGE_OVER_TIME;
	burn.strength = 2.0f;			// per second per stack
	burn.duration = 1.5f;
	burn.maxStacks = 3;
	AddEffect(5, burn);
	AddEffect(5, burn);
	std::map<uint32_t, float> dmg;
	UpdateEffects(1.0f, Collect, &dmg);
	CHECK_NEAR(dmg[5], 4.0f, 1e-5f);
	UpdateEffects(1.0f, Collect, &dmg);		// only 0.5 s left
	CHECK_NEAR(dmg[5], 6.0f, 1e-5f);
	UpdateEffects(1.0f, Collect, &dmg);
	CHECK_NEAR(dmg[5], 6.0f, 1e-5f);
	CHECK(!Active());
}

TEST(small_damage_steps_add_up)
{
	ResetModifiers();
	StatusEffect burn;
	burn.kind = EFFECT_DAMAGE_OVER_TIME;
	burn.strength = 4.0f;
	burn.duration = 2.0f;
	AddEffect(6, burn);
	std::map<uint32_t, float> dmg;
	for (int i = 0; i < 120; ++i)			// 2 s at 60 frames per second
		UpdateEffects(1.0f / 60.0f, Collect, &dmg);
	UpdateEffects(1.0f / 60.0f, Collect, &dmg);
	CHECK_NEAR(dmg[6], 8.0f, 0.25f);
	CHECK(!Active());
}

TEST(effect_slots_are_limited)
{
	ResetModifiers();
	StatusEffect e;
	e.kind = EFFECT_STAT;
	e.stat = STAT_HEAT;
	e.strength = 1.0f;
	e.duration = 1.0f;
	for (int i = 0; i < kMaxEffectsPerUnit; ++i) {
		e.source = (uint32_t)i;
		CHECK(AddEffect(1, e));
	}
	e.source = 999;
	CHECK(!AddEffect(1, e));
	e.duration = 0.0f;
	CHECK(!AddEffect(2, e));
	CHECK(EffectStacks(2, EFFECT_STAT, STAT_HEAT, 999) == 0);
}

TEST(damage_scaling_rounds_to_network_steps)
{
	CHECK_EQ(ScaleDamage(10.0f, 1.0f), 10.0f);
	CHECK_EQ(ScaleDamage(10.0f, 1.13f), 11.25f);	// 11.3 -> 11.25
	CHECK_EQ(ScaleDamage(1.0f, 0.1f), 0.0f);
	CHECK_EQ(ScaleDamage(200.0f, 2.0f), 255.0f);
	CHECK_EQ(ScaleDamage(5.0f, -1.0f), 0.0f);
}

TEST(ammo_use_carries_fractions)
{
	ResetModifiers();
	CHECK_EQ(AmmoUse(1, 3), 3L);			// no modifier
	Modifiers m;
	m.value[STAT_AMMO] = 0.5f;
	SetModifiers(1, m);
	long total = 0;
	for (int i = 0; i < 10; ++i)
		total += AmmoUse(1, 1);
	CHECK_EQ(total, 5L);
	m.value[STAT_AMMO] = 2.0f;
	SetModifiers(1, m);
	CHECK_EQ(AmmoUse(1, 3), 6L);
	ResetModifiers();
}

TEST(weapon_classes_from_names)
{
	CHECK_EQ(WeaponClassOfName("ER PPC"), (int)WEAPON_PPC);
	CHECK_EQ(WeaponClassOfName("Clan ER Large Laser"), (int)WEAPON_LASER);
	CHECK_EQ(WeaponClassOfName("Flamer Array"), (int)WEAPON_FLAMER);
	CHECK_EQ(WeaponClassOfName("Light Gauss Rifle"), (int)WEAPON_GAUSS);
	CHECK_EQ(WeaponClassOfName("Heavy Ultra Autocannon (AC20)"), (int)WEAPON_AUTOCANNON);
	CHECK_EQ(WeaponClassOfName("MG Array"), (int)WEAPON_MACHINEGUN);
	CHECK_EQ(WeaponClassOfName("Swarm LRM5 Rack"), (int)WEAPON_LRM);
	CHECK_EQ(WeaponClassOfName("Clan Streak SRM2 Pack"), (int)WEAPON_SRM);
	CHECK_EQ(WeaponClassOfName("Long Tom Cannon"), (int)WEAPON_OTHER);
	CHECK_EQ(WeaponClassOfName("Heat Sink"), (int)WEAPON_OTHER);
}

TEST(class_mods_touch_only_their_class)
{
	ResetModifiers();
	Modifiers base;
	base.value[STAT_DAMAGE_DEALT] = 1.5f;
	SetModifiers(9, base);
	Modifiers cls;
	cls.value[STAT_DAMAGE_DEALT] = 2.0f;
	cls.value[STAT_AMMO] = 0.5f;
	HitEffects hit;
	hit.mark = 0.1f;
	hit.markSeconds = 3.0f;
	SetClassMod(9, WEAPON_LASER, cls, hit);
	CHECK_NEAR(ClassMultiplier(9, WEAPON_LASER, STAT_DAMAGE_DEALT), 3.0f, 1e-6f);
	CHECK_NEAR(ClassMultiplier(9, WEAPON_PPC, STAT_DAMAGE_DEALT), 1.5f, 1e-6f);
	CHECK_NEAR(ClassMultiplier(9, WEAPON_OTHER, STAT_DAMAGE_DEALT), 1.5f, 1e-6f);
	CHECK(ClassHitEffects(9, WEAPON_LASER) != nullptr);
	CHECK(ClassHitEffects(9, WEAPON_SRM) == nullptr);
	CHECK(ClassHitEffects(8, WEAPON_LASER) == nullptr);
	CHECK_EQ(AmmoUse(9, 2, WEAPON_LASER), 1L);
	CHECK_EQ(AmmoUse(9, 2, WEAPON_SRM), 2L);
	// a unit with only a class mod stays in the table
	SetModifiers(9, Modifiers());
	CHECK(Active());
	CHECK_NEAR(ClassMultiplier(9, WEAPON_LASER, STAT_DAMAGE_DEALT), 2.0f, 1e-6f);
	SetClassMod(9, WEAPON_OTHER, Modifiers(), HitEffects());
	CHECK(!Active());
}
