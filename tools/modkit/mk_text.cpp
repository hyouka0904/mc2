// SPDX-License-Identifier: GPL-3.0-only
#include "mk_text.h"
#include "string_table.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace mc2mk {

mc2mod::StringLookup gameStrings()
{
    mc2mod::StringLookup l;
    l.id = [](const std::string& name, unsigned* id) {
        const mc2strings::Record* r = mc2strings::findName(name.c_str());
        if (r)
            *id = r->id;
        return r != nullptr;
    };
    l.english = [](unsigned id) -> const char* {
        const mc2strings::Record* r = mc2strings::findId(id);
        return r ? r->english : nullptr;
    };
    return l;
}

std::vector<std::string> checkModText(const std::string& mod_dir, std::vector<std::string>* counts)
{
    std::vector<std::string> errors;
    std::error_code ec;
    const fs::path base = fs::u8path(mod_dir) / "content" / "localization";
    for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path file = it->path() / "strings.txt";
        if (!fs::is_regular_file(file, ec))
            continue;
        std::ifstream f(file, std::ios::binary);
        std::stringstream text;
        text << f.rdbuf();
        const std::string where = "localization/" + it->path().filename().u8string() + "/strings.txt";
        const auto entries = mc2mod::parseStrings(text.str(), gameStrings(), where, &errors);
        if (counts)
            counts->push_back(where + ": " + std::to_string(entries.size()) + " entries");
    }
    return errors;
}

std::vector<std::string> textLanguages(const std::string& game_dir, const std::string& mod_dir)
{
    std::vector<std::string> codes{"en"};
    auto scan = [&](const fs::path& base, const char* needs) {
        std::error_code ec;
        for (fs::directory_iterator it(base, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string code = it->path().filename().u8string();
            if (it->is_directory(ec) && fs::exists(it->path() / needs, ec) &&
                std::find(codes.begin(), codes.end(), code) == codes.end())
                codes.push_back(code);
        }
    };
    if (!game_dir.empty())
        scan(fs::u8path(game_dir) / "localization", "language.ini");
    if (!mod_dir.empty())
        scan(fs::u8path(mod_dir) / "content" / "localization", "language.ini");
    std::sort(codes.begin() + 1, codes.end());
    return codes;
}

} // namespace mc2mk
