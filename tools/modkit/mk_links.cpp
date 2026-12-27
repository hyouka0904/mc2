// SPDX-License-Identifier: GPL-3.0-only
// Which game files belong together (F16); see mk_links.h.

#include "mk_links.h"
#include "mk_project.h"

#include <cstdlib>
#include <sstream>

namespace mc2mk {

namespace {

// name (lower case, no folder) -> model path, for one folder
typedef std::map<std::string, std::string> Owners;

// What one .ini says about models; paths of files the game has, or "".
struct IniModels {
    std::string name; // of the .ini, lower case
    std::string main;
    std::vector<ModelVariant> variants;
};

std::vector<IniModels> iniModels(const GameFiles& game, const std::string& dir)
{
    std::vector<IniModels> out;
    const std::string prefix = dir + "/";
    for (auto it = game.files().lower_bound(prefix);
         it != game.files().end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it) {
        Bytes b;
        if (extension(it->first) != ".ini" || lower(dirName(it->first)) != dir || !game.read(it->first, &b))
            continue;
        std::map<std::string, std::string> keys; // "section/key" -> value
        std::string section, line;
        std::istringstream in(lower(std::string(b.begin(), b.end())));
        while (std::getline(in, line)) {
            const size_t open = line.find_first_not_of(" \t\r");
            if (open == std::string::npos || line.compare(open, 2, "//") == 0)
                continue;
            if (line[open] == '[') {
                section = line.substr(open + 1, line.find(']') - open - 1);
                continue;
            }
            // <type> <key> = <value>, the type may touch the key
            const size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const size_t end = line.find_last_not_of(" \t", eq ? eq - 1 : 0);
            const size_t start = line.find_last_of(" \t", end);
            const size_t from = start == std::string::npos ? 0 : start + 1;
            const std::string key = line.substr(from, end - from + 1);
            const size_t q = line.find('"', eq);
            std::string value;
            if (q != std::string::npos)
                value = line.substr(q + 1, line.find('"', q + 1) - q - 1);
            else
                value = line.substr(eq + 1);
            keys.insert(std::make_pair(section + "/" + key, value));
        }
        auto model = [&](const std::string& key) {
            auto k = keys.find(key);
            const std::string p = k == keys.end() || k->second.empty() ? "" : prefix + k->second + ".tgl";
            return !p.empty() && game.find(p) ? p : std::string();
        };
        IniModels m;
        m.name = lower(stem(it->first));
        m.main = model("tgldata/filename0");
        if (m.main.empty())
            m.main = model("tgldata/filename");
        if (m.main.empty())
            continue;
        auto add = [&](const std::string& p, ModelVariant::Kind kind, float distance) {
            if (p.empty() || p == m.main)
                return;
            for (const ModelVariant& v : m.variants)
                if (v.path == p)
                    return;
            m.variants.push_back(ModelVariant{p, kind, distance});
        };
        for (int i = 1; i < 8; ++i)
            add(model("tgldata/filename" + std::to_string(i)), ModelVariant::Far,
                float(atof(keys["tgldata/distance" + std::to_string(i)].c_str())));
        add(model("tgldata/shadowname"), ModelVariant::Shadow, 0);
        add(model("tgldamage/filename"), ModelVariant::Wreck, 0);
        out.push_back(m);
    }
    return out;
}

Owners ownersIn(const GameFiles& game, const std::string& dir)
{
    Owners out;
    const std::string prefix = dir + "/";
    for (const auto& kv : game.files())
        if (kv.first.compare(0, prefix.size(), prefix) == 0 && lower(dirName(kv.first)) == dir &&
            extension(kv.first) == ".tgl")
            out[lower(stem(kv.first))] = kv.first;
    for (const IniModels& m : iniModels(game, dir))
        out[m.name] = m.main;
    return out;
}

std::string ownerOf(const std::string& agl, const Owners& owners)
{
    const std::string name = lower(stem(agl));
    std::string best, model, like;
    size_t best_like = 4;
    for (const auto& kv : owners) {
        const std::string& s = kv.first;
        if (!s.empty() && name.compare(0, s.size(), s) == 0) {
            if (s.size() > best.size()) {
                best = s;
                model = kv.second;
            }
            continue;
        }
        // "autocannoncamoopen1" moves "autocannoncamo1"
        size_t same = 0, tail = 0;
        while (same < s.size() && same < name.size() && s[same] == name[same])
            ++same;
        while (tail < s.size() - same && tail < name.size() - same && isdigit((unsigned char)s[s.size() - 1 - tail]) &&
               s[s.size() - 1 - tail] == name[name.size() - 1 - tail])
            ++tail;
        if (tail && same + tail == s.size() && s.size() > best_like) {
            best_like = s.size();
            like = kv.second;
        }
    }
    return best.empty() ? like : model;
}

} // namespace

std::string modelForAnimation(const std::string& agl, const GameFiles& game)
{
    return ownerOf(agl, ownersIn(game, lower(dirName(agl))));
}

std::map<std::string, std::string> animationModels(const GameFiles& game)
{
    std::map<std::string, std::string> out;
    std::map<std::string, Owners> dirs;
    for (const auto& kv : game.files()) {
        if (extension(kv.first) != ".agl")
            continue;
        const std::string dir = lower(dirName(kv.first));
        if (!dirs.count(dir))
            dirs[dir] = ownersIn(game, dir);
        const std::string m = ownerOf(kv.first, dirs[dir]);
        if (!m.empty())
            out[kv.first] = m;
    }
    return out;
}

std::vector<ModelVariant> modelVariants(const std::string& tgl, const GameFiles& game)
{
    std::vector<ModelVariant> out;
    const std::string path = lower(tgl);
    for (const IniModels& m : iniModels(game, lower(dirName(tgl)))) {
        if (lower(m.main) != path)
            continue;
        for (const ModelVariant& v : m.variants) {
            bool have = false;
            for (const ModelVariant& o : out)
                have = have || o.path == v.path;
            if (!have)
                out.push_back(v);
        }
    }
    return out;
}

bool writeVariants(const std::string& mod_dir, const std::string& tgl, const Bytes& model, const Bytes& previous,
                   const GameFiles& game, std::vector<ModelVariant>* written, std::string* error)
{
    for (const ModelVariant& v : modelVariants(tgl, game)) {
        if (v.kind == ModelVariant::Wreck)
            continue;
        const std::string file = contentPath(mod_dir, v.path);
        Bytes now;
        if (readFile(file, &now) && now != previous && now != model)
            continue;
        if (!writeFile(file, model, error))
            return false;
        written->push_back(v);
    }
    return true;
}

} // namespace mc2mk
