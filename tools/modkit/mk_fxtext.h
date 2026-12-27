// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_FXTEXT_H
#define MC2_MK_FXTEXT_H

// Text values of effects, shared by mk_fx.cpp and mk_fxdir.cpp only.

#include "mk_fx.h"

namespace mc2mk {

std::string fxNumber(float v); // the shortest text that reads back to the same bits
bool fxParseNumber(const std::string& text, float* out);
bool fxParseUint(const std::string& text, uint32_t* out);
std::vector<std::string> fxWords(const std::string& s); // "names in quotes" stay one word
std::string fxQuoted(const std::string& s);
std::string fxLookText(const FxLook& l);
bool parseFxLook(const std::string& text, FxLook* l, std::string* error);
std::string fxFieldText(const FxFieldDef& d, const FxField& f);
bool fxParseField(const std::string& text, const FxFieldDef& d, FxField* f, std::string* error);
bool fxKindFromName(const std::string& s, FxKind* k);
bool fxHasCycle(const FxLibrary& lib, std::string* name);
void fxRenumber(FxEffect* e, const std::map<uint32_t, uint32_t>& to);
FxCurve constantCurve1(char type, float v);

} // namespace mc2mk

#endif
