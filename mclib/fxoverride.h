// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_FXOVERRIDE_H
#define MC2_FXOVERRIDE_H

// The game's effects and what mods change of them (F17).
//
//   data/effects/mc2.fx           every effect (a mod may replace it whole)
//   data/effects/<name>.fx        mods: one effect with its parts; takes the
//                                 place of the effect of that name, or is new
//   data/effects/weapon_<n>.fit   mods: row n of data/objects/effects.csv:
//                                 its effects, and how its bolt looks
//
// All of it is display only, so players of a LAN game may differ
// (mods/mod_system.h, client part). The files are written by the mod tools
// (tools/modkit/mk_fx.h).

#include "fxcheck.h"

// Creates gosFX::EffectLibrary::Instance from mc2.fx and the mods. The
// caller has made gosFX::Heap current.
void loadEffectLibrary(void);

// What the mods set for a row of effects.csv; NULL when nothing.
const FxWeaponSettings* fxWeaponSettings(long row);

#endif
