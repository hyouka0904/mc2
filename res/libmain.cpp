#include "libmain.h"
#include "string_table.h"
#include <cctype>
#include <charconv>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <utility>

// Layers, first match wins: the current language (its pack, then mods),
// the mods' English text when the language has none, the original English.
static std::map<unsigned int, std::string> localizedStrings;
static std::map<unsigned int, std::string> fallbackStrings;

// Any language but English: localization/<code>/strings.tsv in the game
// directory ("<number><TAB><text>"). The code comes from the game
// (gos_language); nothing here knows which languages exist.
static void loadLanguage(const char* language)
{
    if (!language || !*language || std::strcmp(language, "en") == 0)
        return;
    for (const char* c = language; *c; ++c)
        if (!std::isalnum((unsigned char)*c) && *c != '-')
            return; // a folder name, never a path

    std::ifstream translations(std::string("localization/") + language + "/strings.tsv");
    for (std::string line; std::getline(translations, line); ) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const auto separator = line.find('\t');
        if (separator == std::string::npos)
            continue;

        unsigned int id = 0;
        const char* end = line.data() + separator;
        const auto result = std::from_chars(line.data(), end, id);
        if (result.ec != std::errc() || result.ptr != end || !getEnglishStringById__(id))
            continue;

        std::string translated = line.substr(separator + 1);
        for (size_t pos = 0; (pos = translated.find("\\n", pos)) != std::string::npos; ++pos)
            translated.replace(pos, 2, 1, '\n');
        if (!translated.empty())
            localizedStrings.emplace(id, std::move(translated));
    }
}

void initStringResources__(const char* language)
{
    localizedStrings.clear();
    fallbackStrings.clear();
    loadLanguage(language);
}

void freeStringResources__()
{
    localizedStrings.clear();
    fallbackStrings.clear();
}

const char* getEnglishStringById__(unsigned int id)
{
    const mc2strings::Record* r = mc2strings::findId(id);
    return r ? r->english : 0;
}

const char* getStringById__(unsigned int id)
{
    const auto localized = localizedStrings.find(id);
    if (localized != localizedStrings.end())
        return localized->second.c_str();
    const auto fallback = fallbackStrings.find(id);
    if (fallback != fallbackStrings.end())
        return fallback->second.c_str();
    return getEnglishStringById__(id);
}

int getStringIdByName__(const char* name, unsigned int* id)
{
    const mc2strings::Record* r = name ? mc2strings::findName(name) : 0;
    if (!r)
        return 0;
    if (id)
        *id = r->id;
    return 1;
}

void setStringOverride__(unsigned int id, const char* text, int layer)
{
    if (!text || !getEnglishStringById__(id))
        return;
    (layer == MC2RES_LAYER_FALLBACK ? fallbackStrings : localizedStrings)[id] = text;
}
