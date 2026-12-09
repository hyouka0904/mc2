// SPDX-License-Identifier: GPL-3.0-only
// Languages of the game, as data. English is built in (the string table in
// the resource library, the original fonts). Every other language is a
// folder localization/<code>/ in the game directory:
//
//   language.ini   [language] code, name (in the language itself),
//                  english_name; [ui] settings for this language's layout
//   strings.tsv    "<string number><TAB><text>" (scripts/build_language_pack.py)
//   fonts/         the game's fonts with this language's characters
//
// No code names a language: a new one is a new folder. Mods can add or
// replace these files like any other game file; a mod's language has
// strings.txt ("IDS_NAME<TAB>text", mods/mod_strings.h) instead of
// strings.tsv. The running game (no `root`) also lists those languages.
#ifndef GOS_LANGUAGE_H
#define GOS_LANGUAGE_H

#include <string>
#include <vector>

struct gos_LanguageInfo {
    std::string code;        // "en", "zh-TW"
    std::string name;        // in the language itself: "English", "\xe7\xb9\x81..."
    std::string englishName; // "English", "Traditional Chinese"
};

// The code every game has
#define GOS_DEFAULT_LANGUAGE "en"

// English first, then every installed language by code. A folder counts when
// its language.ini names the folder's code and strings.tsv exists. `root` is
// the game directory (default: the current one).
std::vector<gos_LanguageInfo> gos_ListLanguages(const char* root = nullptr);
bool gos_LanguageInstalled(const char* code, const char* root = nullptr);

// The language the game runs in (set once at start, before the strings load)
void gos_SetLanguage(const char* code, const char* root = nullptr);
const char* gos_LanguageCode();
bool gos_LanguageIsDefault();
const gos_LanguageInfo& gos_LanguageInfoCurrent();

// "localization/<code>/<relative>" for the current language, or "" in English
std::string gos_LanguageFile(const char* relative);

// A [ui] setting of the current language's language.ini, or `fallback`
std::string gos_LanguageSetting(const char* key, const char* fallback = "");

// Parses a language.ini text (exposed for tests): fills `info` and `ui`
bool gos_ParseLanguageIni(const std::string& text, gos_LanguageInfo* info,
                          std::vector<std::pair<std::string, std::string>>* ui);

// Copies shown text (UTF-8) into a buffer of `size` bytes, always ending it,
// and cuts a text that does not fit before a whole character, never inside
// one (a translated name can be longer than the original's buffer).
void gos_CopyText(char* dst, const char* src, size_t size);

#endif // GOS_LANGUAGE_H
