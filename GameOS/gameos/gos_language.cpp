// SPDX-License-Identifier: GPL-3.0-only
#include "gos_language.h"

#include <algorithm>
#include <cctype>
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

bool readPack(const fs::path& dir, gos_LanguageInfo* info,
              std::vector<std::pair<std::string, std::string>>* ui)
{
    std::ifstream f(dir / "language.ini", std::ios::binary);
    if (!f)
        return false;
    std::stringstream text;
    text << f.rdbuf();
    std::error_code ec;
    return gos_ParseLanguageIni(text.str(), info, ui) && info->code == dir.filename().u8string() &&
           fs::is_regular_file(dir / "strings.tsv", ec);
}

} // namespace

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
    for (fs::directory_iterator it(base(root), ec), end; !ec && it != end; it.increment(ec)) {
        gos_LanguageInfo info;
        if (it->is_directory(ec) && it->path().filename() != GOS_DEFAULT_LANGUAGE &&
            readPack(it->path(), &info, nullptr))
            found.push_back(info);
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
    return readPack(base(root) / code, &info, nullptr);
}

void gos_SetLanguage(const char* code, const char* root)
{
    Current& c = current();
    c = Current();
    if (!code || !validCode(code) || std::string(code) == GOS_DEFAULT_LANGUAGE)
        return;
    Current pack;
    if (readPack(base(root) / code, &pack.info, &pack.ui))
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
