// SPDX-License-Identifier: GPL-3.0-only
#include "coop/gamerules.h"
#include "coop/coopconfig.h"
#include "coop/modifiers.h"

#include "mclib.h"
#include "gameobj.h"
#include "multplyr.h"

extern MultiPlayer* MPlayer;

namespace coop {

bool NewModeRoom()
{
	return MPlayer && IsNewGameMode(MPlayer->missionSettings);
}

long ShotAmmo(uint32_t unit, long amount)
{
	if (MPlayer && !MPlayer->isServer() && IsNewGameMode(MPlayer->missionSettings))
		return 0;
	if (amount > 0 && Active())
		return AmmoUse(unit, amount);
	return amount;
}

float WeaponRange(uint32_t unit, float range)
{
	return range * UnitScale(unit, STAT_RANGE);
}

float WeaponHeat(uint32_t unit, float heat)
{
	return heat * UnitScale(unit, STAT_HEAT);
}

float HitChance(uint32_t unit, float chance)
{
	return chance * UnitScale(unit, STAT_ACCURACY);
}

float DamageDealt(uint32_t attacker, float damage)
{
	if (!attacker || !Active())
		return damage;
	return ScaleDamage(damage, Multiplier(attacker, STAT_DAMAGE_DEALT));
}

_WeaponShotInfo* DamageTaken(uint32_t unit, _WeaponShotInfo* shot, _WeaponShotInfo& scratch)
{
	if (!Active())
		return shot;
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
