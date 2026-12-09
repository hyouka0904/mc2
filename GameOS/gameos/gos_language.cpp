// SPDX-License-Identifier: GPL-3.0-only
#include "gos_language.h"
#include "mods/gos_mods.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

namespace fs = std::filesystem;

namespace {

struct Current {
    gos_LanguageInfo info{GOS_DEFAULT_LANGUAGE, "English", "English"};
    std::vector<std::pair<std::string, std::string>> ui;
};

Current& current()
{
    static Current c;
    return c;
}

std::string trim(const std::string& s)
{
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b]))
        ++b;
    while (e > b && std::isspace((unsigned char)s[e - 1]))
        --e;
    return s.substr(b, e - b);
}

fs::path base(const char* root)
{
    return fs::u8path(root && *root ? root : ".") / "localization";
}

// A code is the folder name: letters, digits and '-' only, so it can never
// leave localization/
bool validCode(const std::string& code)
{
    return !code.empty() && code.size() <= 16 &&
           std::all_of(code.begin(), code.end(),
                       [](char c) { return std::isalnum((unsigned char)c) || c == '-'; });
}

bool sameCode(const std::string& a, const std::string& b)
{
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower((unsigned char)x) == std::tolower((unsigned char)y);
           });
}

// The file a mod provides for localization/<folder>/<name> ("" if none).
// Only the running game (no root) uses mods.
std::string modFile(const char* root, const std::string& folder, const char* name)
{
    if (root && *root)
        return std::string();
    const char* p = gos_ModResolvePath(("localization/" + folder + "/" + name).c_str());
    return p ? p : "";
}

// A pack in the game directory or from a mod: language.ini that names the
// folder's code and the texts (strings.tsv built by
// scripts/build_language_pack.py, or a mod's strings.txt).
bool readPack(const char* root, const std::string& folder, gos_LanguageInfo* info,
              std::vector<std::pair<std::string, std::string>>* ui)
{
    const fs::path dir = base(root) / fs::u8path(folder);
    const std::string mod_ini = modFile(root, folder, "language.ini");
    std::ifstream f(mod_ini.empty() ? dir / "language.ini" : fs::u8path(mod_ini), std::ios::binary);
    if (!f)
        return false;
    std::stringstream text;
    text << f.rdbuf();
    if (!gos_ParseLanguageIni(text.str(), info, ui))
        return false;
    // a mod's folders are listed in lowercase
    if (mod_ini.empty() ? info->code != folder : !sameCode(info->code, folder))
        return false;
    std::error_code ec;
    return fs::is_regular_file(dir / "strings.tsv", ec) || !modFile(root, folder, "strings.tsv").empty() ||
           !modFile(root, folder, "strings.txt").empty();
}

} // namespace

void gos_CopyText(char* dst, const char* src, size_t size)
{
    if (!dst || !size)
        return;
    if (!src)
        src = "";
    size_t n = 0;
    while (src[n] && n < size - 1)
        n++;
    // cut before the character whose bytes run past the buffer
    if (src[n] && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80) {
        while (n > 0 && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80)
            n--;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool gos_ParseLanguageIni(const std::string& text, gos_LanguageInfo* info,
                          std::vector<std::pair<std::string, std::string>>* ui)
{
    std::istringstream in(text);
    std::string line, section;
    gos_LanguageInfo out;
    std::vector<std::pair<std::string, std::string>> settings;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (section.empty() && line.compare(0, 3, "\xef\xbb\xbf") == 0)
            line.erase(0, 3); // UTF-8 BOM
        const size_t comment = line.find_first_of(";#");
        if (comment != std::string::npos)
            line.erase(comment);
        line = trim(line);
        if (line.empty())
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (section == "language") {
            if (key == "code")
                out.code = value;
            else if (key == "name")
                out.name = value;
            else if (key == "english_name")
                out.englishName = value;
        } else if (section == "ui") {
            settings.emplace_back(key, value);
        }
    }
    if (!validCode(out.code))
        return false;
    if (out.englishName.empty())
        out.englishName = out.code;
    if (out.name.empty())
        out.name = out.englishName;
    if (info)
        *info = out;
    if (ui)
        *ui = std::move(settings);
    return true;
}

std::vector<gos_LanguageInfo> gos_ListLanguages(const char* root)
{
    std::vector<gos_LanguageInfo> list{{GOS_DEFAULT_LANGUAGE, "English", "English"}};
    std::error_code ec;
    std::vector<gos_LanguageInfo> found;
    auto known = [&](const std::string& code) {
        return sameCode(code, GOS_DEFAULT_LANGUAGE) ||
               std::any_of(found.begin(), found.end(),
                           [&](const gos_LanguageInfo& i) { return sameCode(i.code, code); });
    };
    for (fs::directory_iterator it(base(root), ec), end; !ec && it != end; it.increment(ec)) {
        gos_LanguageInfo info;
        const std::string folder = it->path().filename().u8string();
        if (it->is_directory(ec) && !known(folder) && readPack(root, folder, &info, nullptr))
            found.push_back(info);
    }
    // languages that only mods add
    if (!root || !*root) {
        const std::string prefix = "localization/";
        for (const std::string& path : gos_ModPathsUnder(prefix.c_str())) {
            const size_t slash = path.find('/', prefix.size());
            if (slash == std::string::npos || path.compare(slash, std::string::npos, "/language.ini") != 0)
                continue;
            const std::string folder = path.substr(prefix.size(), slash - prefix.size());
            gos_LanguageInfo info;
            if (validCode(folder) && !known(folder) && readPack(root, folder, &info, nullptr))
                found.push_back(info);
        }
    }
    std::sort(found.begin(), found.end(),
              [](const gos_LanguageInfo& a, const gos_LanguageInfo& b) { return a.code < b.code; });
    list.insert(list.end(), found.begin(), found.end());
    return list;
}

bool gos_LanguageInstalled(const char* code, const char* root)
{
    if (!code || !validCode(code))
        return false;
    if (std::string(code) == GOS_DEFAULT_LANGUAGE)
        return true;
    gos_LanguageInfo info;
    return readPack(root, code, &info, nullptr);
}

void gos_SetLanguage(const char* code, const char* root)
{
    Current& c = current();
    c = Current();
    if (!code || !validCode(code) || std::string(code) == GOS_DEFAULT_LANGUAGE)
        return;
    Current pack;
    if (readPack(root, code, &pack.info, &pack.ui))
        c = std::move(pack);
}

const char* gos_LanguageCode()
{
    return current().info.code.c_str();
}

bool gos_LanguageIsDefault()
{
    return current().info.code == GOS_DEFAULT_LANGUAGE;
}

const gos_LanguageInfo& gos_LanguageInfoCurrent()
{
    return current().info;
}

std::string gos_LanguageFile(const char* relative)
{
    if (gos_LanguageIsDefault() || !relative)
        return std::string();
    return "localization/" + current().info.code + "/" + relative;
}

std::string gos_LanguageSetting(const char* key, const char* fallback)
{
    for (const auto& kv : current().ui)
        if (kv.first == key)
            return kv.second;
    return fallback ? fallback : "";
}
