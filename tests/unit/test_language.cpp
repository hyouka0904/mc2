// SPDX-License-Identifier: GPL-3.0-only
// Languages as data (GameOS/gameos/gos_language.cpp): language.ini parsing,
// which localization/<code> folders count, the current language's files and
// [ui] settings. No code names a language, so the tests make up their own.

#include "mc2test.h"

#include "gos_language.h"
#include "mods/gos_mods.h"

#include <filesystem>
#include <fstream>
#include <random>

namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device rd;
        path = fs::temp_directory_path() / ("mc2lang_" + std::to_string(rd()) + std::to_string(rd()));
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
    std::string str() const { return path.string(); }
};

void write(const fs::path& p, const std::string& text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

void pack(const TempDir& t, const std::string& folder, const std::string& ini, bool strings = true)
{
    write(t.path / "localization" / folder / "language.ini", ini);
    if (strings)
        write(t.path / "localization" / folder / "strings.tsv", "1\tx\n");
}

} // namespace

TEST(copies_text_without_splitting_a_character)
{
    char buf[6];
    gos_CopyText(buf, "abc", sizeof(buf));
    CHECK(std::string(buf) == "abc");
    gos_CopyText(buf, "abcdefgh", sizeof(buf));
    CHECK(std::string(buf) == "abcde");
    // two 3-byte characters: the second would end past the buffer
    gos_CopyText(buf, "\xe4\xb8\x80\xe4\xba\x8c", sizeof(buf));
    CHECK(std::string(buf) == "\xe4\xb8\x80");
    gos_CopyText(buf, "ab\xe4\xb8\x80\xe4\xba\x8c", sizeof(buf));
    CHECK(std::string(buf) == "ab\xe4\xb8\x80");
    gos_CopyText(buf, nullptr, sizeof(buf));
    CHECK(buf[0] == '\0');
}

TEST(parses_language_ini)
{
    gos_LanguageInfo info;
    std::vector<std::pair<std::string, std::string>> ui;
    CHECK(gos_ParseLanguageIni("\xef\xbb\xbf; comment\r\n[language]\r\ncode = xx-YY\r\nname = Ixx\r\n"
                               "english_name = Test ; trailing\r\n[ui]\r\nmain_menu_help_font = a14.d3f\r\n",
                               &info, &ui));
    CHECK_EQ(info.code, std::string("xx-YY"));
    CHECK_EQ(info.name, std::string("Ixx"));
    CHECK_EQ(info.englishName, std::string("Test"));
    CHECK_EQ(ui.size(), (size_t)1);
    CHECK_EQ(ui[0].second, std::string("a14.d3f"));
    // a code is a folder name: never a path
    CHECK(!gos_ParseLanguageIni("[language]\ncode = ../x\n", &info, nullptr));
    CHECK(!gos_ParseLanguageIni("[language]\nname = no code\n", &info, nullptr));
}

TEST(lists_english_first_then_installed_packs)
{
    TempDir t;
    pack(t, "zz", "[language]\ncode = zz\nname = Zed\nenglish_name = Zedish\n");
    pack(t, "aa", "[language]\ncode = aa\n");
    pack(t, "nostrings", "[language]\ncode = nostrings\n", false);  // no strings.tsv
    pack(t, "wrong", "[language]\ncode = other\n");                  // code is not the folder
    write(t.path / "localization" / "loose.txt", "x");
    const auto list = gos_ListLanguages(t.str().c_str());
    CHECK_EQ(list.size(), (size_t)3);
    CHECK_EQ(list[0].code, std::string("en"));
    CHECK_EQ(list[1].code, std::string("aa"));
    CHECK_EQ(list[1].englishName, std::string("aa"));
    CHECK_EQ(list[2].name, std::string("Zed"));
    CHECK(gos_LanguageInstalled("zz", t.str().c_str()));
    CHECK(gos_LanguageInstalled("en", t.str().c_str()));
    CHECK(!gos_LanguageInstalled("nostrings", t.str().c_str()));
    CHECK(!gos_LanguageInstalled("../zz", t.str().c_str()));
    // no localization folder: English only
    TempDir empty;
    CHECK_EQ(gos_ListLanguages(empty.str().c_str()).size(), (size_t)1);
}

TEST(current_language_files_and_settings)
{
    TempDir t;
    pack(t, "zz", "[language]\ncode = zz\n[ui]\nmain_menu_help_font = big.d3f\n");
    gos_SetLanguage("zz", t.str().c_str());
    CHECK_EQ(std::string(gos_LanguageCode()), std::string("zz"));
    CHECK(!gos_LanguageIsDefault());
    CHECK_EQ(gos_LanguageFile("fonts/a"), std::string("localization/zz/fonts/a"));
    CHECK_EQ(gos_LanguageSetting("main_menu_help_font"), std::string("big.d3f"));
    CHECK_EQ(gos_LanguageSetting("missing", "fb"), std::string("fb"));
    // a language that is not installed falls back to English
    gos_SetLanguage("qq", t.str().c_str());
    CHECK(gos_LanguageIsDefault());
    CHECK_EQ(gos_LanguageFile("fonts/a"), std::string());
    CHECK_EQ(gos_LanguageSetting("main_menu_help_font"), std::string());
}

TEST(mods_add_and_change_languages)
{
    // the running game (no root) also sees mod files under localization/
    TempDir game, mods;
    pack(game, "aa", "[language]\ncode = aa\nname = Aa\n");
    write(mods.path / "m" / "mod.ini", "[mod]\nid = m\nversion = 1.0.0\n");
    write(mods.path / "m" / "content" / "localization" / "Xx-Y" / "language.ini",
          "[language]\ncode = Xx-Y\nname = Mod language\n");
    write(mods.path / "m" / "content" / "localization" / "Xx-Y" / "strings.txt", "IDS_MM_EXIT\tX\n");
    // a language.ini alone is no language
    write(mods.path / "m" / "content" / "localization" / "zz" / "language.ini", "[language]\ncode = zz\n");
    write(mods.path / "m" / "content" / "localization" / "aa" / "language.ini",
          "[language]\ncode = aa\nname = Aa by the mod\n");

    const fs::path before = fs::current_path();
    fs::current_path(game.path);
    std::string report;
    REQUIRE(gos_ModsInit(mods.str().c_str(), nullptr, nullptr, &report));
    const auto list = gos_ListLanguages();
    REQUIRE(list.size() == 3);
    CHECK(list[1].code == "Xx-Y" && list[1].name == "Mod language");
    CHECK(list[2].code == "aa" && list[2].name == "Aa by the mod");
    CHECK(gos_LanguageInstalled("Xx-Y"));
    CHECK(!gos_LanguageInstalled("zz"));
    gos_SetLanguage("Xx-Y");
    CHECK(std::string(gos_LanguageCode()) == "Xx-Y");
    gos_SetLanguage(nullptr);
    gos_ModsShutdown();
    CHECK(!gos_LanguageInstalled("Xx-Y"));
    fs::current_path(before);
}
