// SPDX-License-Identifier: GPL-3.0-only
#include "mod_strings.h"

#include <cctype>
#include <map>
#include <regex>
#include <sstream>

namespace mc2mod {

namespace {

// The same expressions as scripts/check_translations.py
const std::regex& printfToken()
{
    static const std::regex re(
        R"(%%|%[-+#0 ]*(?:\d+|\*)?(?:\.(?:\d+|\*))?(?:hh|ll|[hljztL])?[diouxXfFeEgGaAcspn])");
    return re;
}

const std::regex& fileName()
{
    static const std::regex re(R"(^[A-Za-z0-9_./\\-]+\.[A-Za-z0-9]{2,4}$)");
    return re;
}

std::string joinTokens(const std::vector<std::string>& tokens)
{
    std::string s = "[";
    for (size_t i = 0; i < tokens.size(); ++i)
        s += (i ? ", " : "") + tokens[i];
    return s + "]";
}

bool blank(const std::string& s)
{
    for (char c : s)
        if (!std::isspace((unsigned char)c))
            return false;
    return true;
}

} // namespace

std::vector<std::string> printfTokens(const std::string& text)
{
    std::vector<std::string> out;
    for (std::sregex_iterator it(text.begin(), text.end(), printfToken()), end; it != end; ++it)
        out.push_back(it->str());
    return out;
}

bool isFileNameText(const std::string& text)
{
    return std::regex_match(text, fileName());
}

std::string checkStringText(const std::string& original, const std::string& text)
{
    if (blank(text))
        return "the text is empty";
    const std::vector<std::string> want = printfTokens(original), got = printfTokens(text);
    if (want != got)
        return "placeholders " + joinTokens(got) + " differ from the English " + joinTokens(want);
    if (isFileNameText(original) && !isFileNameText(text))
        return "the English text names the file \"" + original +
               "\"; it can only become another file name (game files are named in ASCII)";
    return std::string();
}

std::vector<StringEntry> parseStrings(const std::string& content, const StringLookup& lookup,
                                      const std::string& where, std::vector<std::string>* problems)
{
    std::vector<StringEntry> entries;
    std::map<unsigned, size_t> seen;
    std::istringstream in(content);
    std::string line;
    int lineno = 0;
    auto report = [&](const std::string& why) {
        if (problems)
            problems->push_back(where + ":" + std::to_string(lineno) + ": " + why);
    };
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (lineno == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0)
            line.erase(0, 3); // UTF-8 BOM
        if (blank(line) || line[0] == '#')
            continue;
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            report("expected IDS_NAME<TAB>text");
            continue;
        }
        StringEntry e;
        e.name = line.substr(0, tab);
        e.line = lineno;
        e.text = line.substr(tab + 1);
        for (size_t pos = 0; (pos = e.text.find("\\n", pos)) != std::string::npos; ++pos)
            e.text.replace(pos, 2, 1, '\n');
        if (!lookup.id || !lookup.id(e.name, &e.id)) {
            report(e.name + " is not a game text (not in strings.res.h)");
            continue;
        }
        const char* original = lookup.english ? lookup.english(e.id) : nullptr;
        if (!original) {
            report(e.name + " has no English text");
            continue;
        }
        const std::string why = checkStringText(original, e.text);
        if (!why.empty()) {
            report(e.name + ": " + why);
            continue;
        }
        auto it = seen.find(e.id);
        if (it != seen.end()) {
            entries[it->second] = e;
        } else {
            seen[e.id] = entries.size();
            entries.push_back(e);
        }
    }
    return entries;
}

std::string formatStringLine(const std::string& name, const std::string& text)
{
    std::string out = name + "\t";
    for (char c : text) {
        if (c == '\n')
            out += "\\n";
        else if (c != '\r')
            out += c;
    }
    return out + "\n";
}

} // namespace mc2mod
