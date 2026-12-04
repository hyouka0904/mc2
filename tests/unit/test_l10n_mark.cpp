// SPDX-License-Identifier: GPL-3.0-only
// Which resource texts MC2_L10N_MARK marks as untranslated
// (GameOS/gameos/gameos_res.cpp): shown English text yes; translated text,
// numbers and symbols, and texts that name a file no.

#include "mc2test.h"

#include "gameos.hpp"

TEST(marks_shown_english_text)
{
    CHECK(gos_ShouldMarkString("Unnamed Player"));
    CHECK(gos_ShouldMarkString("After_Mission_%s"));
    CHECK(gos_ShouldMarkString("Hacksaw"));
    CHECK(gos_ShouldMarkString("Mr. Smith"));
    CHECK(gos_ShouldMarkString("%s units left"));
}

TEST(leaves_translated_numbers_and_file_names)
{
    CHECK(!gos_ShouldMarkString("\xe6\x9c\xaa\xe5\x91\xbd\xe5\x90\x8d"));  // translated
    CHECK(!gos_ShouldMarkString("42"));
    CHECK(!gos_ShouldMarkString("%d / %d"));
    CHECK(!gos_ShouldMarkString(""));
    CHECK(!gos_ShouldMarkString("AgencyFB11.d3f"));
    CHECK(!gos_ShouldMarkString("arial8.d3f"));
}
