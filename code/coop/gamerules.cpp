// SPDX-License-Identifier: GPL-3.0-only
#include "coop/gamerules.h"
#include "coop/coopconfig.h"
#include "coop/modifiers.h"

#include "mclib.h"
#include "gameobj.h"
#include "multplyr.h"
#include "cmponent.h"
#include "coop/coophooks.h"

#include <vector>

extern MultiPlayer* MPlayer;

namespace coop {

bool NewModeRoom()
{
	return MPlayer && IsNewGameMode(MPlayer->missionSettings);
}

int WeaponClassOf(long masterId)
{
	static std::vector<signed char> classes;	// per component, filled on first use
	if (masterId < 0 || !MasterComponent::masterList || masterId >= MasterComponent::numComponents)
		return WEAPON_OTHER;
	if ((long)classes.size() != MasterComponent::numComponents) {
		classes.assign(MasterComponent::numComponents, (signed char)WEAPON_OTHER);
		for (long i = 0; i < MasterComponent::numComponents; i++)
			if (MasterComponent::masterList[i].getForm() >= COMPONENT_FORM_WEAPON
				&& MasterComponent::masterList[i].getForm() <= COMPONENT_FORM_WEAPON_MISSILE)
				classes[i] = (signed char)WeaponClassOfName(MasterComponent::masterList[i].getName());
	}
	return classes[masterId];
}

static float Scale(uint32_t unit, Stat stat, long masterId)
{
	if (!Active())
		return 1.0f;
	return ClassMultiplier(unit, WeaponClassOf(masterId), stat);
}

long ShotAmmo(uint32_t unit, long amount, long masterId)
{
	if (MPlayer && !MPlayer->isServer() && IsNewGameMode(MPlayer->missionSettings))
		return 0;
	if (amount > 0 && Active())
		return AmmoUse(unit, amount, WeaponClassOf(masterId));
	return amount;
}

float WeaponRange(uint32_t unit, float range, long masterId)
{
	return range * Scale(unit, STAT_RANGE, masterId);
}

float WeaponHeat(uint32_t unit, float heat, long masterId)
{
	return heat * Scale(unit, STAT_HEAT, masterId);
}

float HitChance(uint32_t unit, float chance, long masterId)
{
	return chance * Scale(unit, STAT_ACCURACY, masterId);
}

float DamageDealt(uint32_t attacker, float damage, long masterId)
{
	if (!attacker || !Active())
		return damage;
	return ScaleDamage(damage, Scale(attacker, STAT_DAMAGE_DEALT, masterId));
}

_WeaponShotInfo* DamageTaken(uint32_t unit, _WeaponShotInfo* shot, _WeaponShotInfo& scratch)
{
	if (!Active())
		return shot;
	OnWeaponHit(unit, shot);
	scratch = *shot;
	scratch.damage = ScaleDamage(scratch.damage, Multiplier(unit, STAT_DAMAGE_TAKEN));
	return &scratch;
}

bool ShowsLowAmmo()
{
	return NewModeRoom();
}

bool MapBringsEnemies(FitIniFile* missionFile)
{
	if (!NewModeRoom() || (missionFile->seekBlock("MissionSettings") != NO_ERR))
		return false;
	char modeName[32] = "";
	return (missionFile->readIdString("GameMode", modeName, 31) == NO_ERR)
		&& (ModeFromName(modeName) == (GameMode)MPlayer->missionSettings.gameMode);
}

} // namespace coop
