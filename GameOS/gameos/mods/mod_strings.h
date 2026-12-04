// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2MOD_STRINGS_H
#define MC2MOD_STRINGS_H

// Game text in mods and language packs (F7).
//
// A mod changes text with content/localization/<code>/strings.txt, the
// format of a language pack's source: one "IDS_NAME<TAB>text" line per
// entry it changes ("\n" in the text is a line break). <code> is "en" for
// the English text or a language code ("zh-TW"); a mod that also has
// localization/<code>/language.ini adds that language. Mods apply in load
// order, the last one wins.
//
// Every entry is checked against the original English text, and a bad
// entry is skipped (never shown): the name must exist, printf placeholders
// must stay the same (the game formats the text), and a text that names a
// file (a font such as "AgencyFB11.d3f") may only become another ASCII file
// name. scripts/check_translations.py makes the same checks on the game's
// own language packs; tests/fixtures/string_checks.tsv holds the cases both
// must agree on.

#include <functional>
#include <string>
#include <vector>

namespace mc2mod {

// Where the names and the original English texts come from: the game asks
// its resource library, the tools link res/string_table.
struct StringLookup {
    std::function<bool(const std::string& name, unsigned* id)> id;
    std::function<const char*(unsigned id)> english; // NULL = no such text
};

struct StringEntry {
    std::string name;
    unsigned id = 0;
    std::string text; // "\n" already turned into a line break
    int line = 0;
};

// printf conversions in order ("%d", "%-5.2f", "%%")
std::vector<std::string> printfTokens(const std::string& text);
// An ASCII file name such as "AgencyFB11.d3f" or "data/x.tga"
bool isFileNameText(const std::string& text);
// "" when `text` may replace `original`, else why not
std::string checkStringText(const std::string& original, const std::string& text);

// Parses a strings.txt. Bad lines are reported as "<where>:<line>: reason"
// and left out; a name listed twice keeps its last line.
std::vector<StringEntry> parseStrings(const std::string& content, const StringLookup& lookup,
                                      const std::string& where, std::vector<std::string>* problems);

// One entry as a strings.txt line (line breaks back to "\n"), with '\n'
std::string formatStringLine(const std::string& name, const std::string& text);

} // namespace mc2mod

#endif
