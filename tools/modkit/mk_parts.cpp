// SPDX-License-Identifier: GPL-3.0-only
// Part matching and restoring (F16); see mk_parts.h.

#include "mk_parts.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <set>
#include <unordered_map>

namespace mc2mk {

namespace {

bool startsWith(const std::string& s, const char* p)
{
    return s.compare(0, strlen(p), p) == 0;
}

// Blender's ".001" for duplicate names
std::string withoutNumber(const std::string& s)
{
    const size_t dot = s.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == s.size())
        return s;
    for (size_t i = dot + 1; i < s.size(); ++i)
        if (!isdigit((unsigned char)s[i]))
            return s;
    return s.substr(0, dot);
}

// The words of a part name in one spelling: "bw_LULeg" -> left upper leg
struct Word {
    const char* text;
    const char* means;
};
const Word kWords[] = {
    // longest first where one starts another
    {"jumpjet", "jump"}, {"jump", "jump"}, {"jet", "jump"}, {"booster", "jump"},
    {"smoke", "smoke"}, {"exhaust", "smoke"}, {"sparks", "sparks"}, {"spark", "sparks"},
    {"dust", "dust"}, {"footprint", "dust"},
    {"weapon", "weapon"}, {"muzzle", "weapon"}, {"barrel", "weapon"}, {"hardpoint", "weapon"},
    {"spotlight", "light"}, {"light", "light"}, {"spot", "spot"}, {"hit", "hit"},
    {"cockpit", "cockpit"}, {"cabin", "cockpit"}, {"head", "cockpit"},
    {"handle", "handle"}, {"joint", "joint"}, {"bone", "joint"}, {"pivot", "joint"},
    {"left", "left"}, {"right", "right"}, {"lft", "left"}, {"rgt", "right"}, {"rght", "right"},
    {"center", "center"}, {"centre", "center"}, {"middle", "center"},
    {"upper", "upper"}, {"lower", "lower"}, {"front", "front"}, {"rear", "back"}, {"back", "back"},
    {"torso", "torso"}, {"chest", "torso"}, {"body", "torso"}, {"spine", "torso"},
    {"pelvis", "hip"}, {"hips", "hip"}, {"hip", "hip"}, {"waist", "hip"},
    {"thigh", "upper leg"}, {"shin", "lower leg"}, {"calf", "lower leg"}, {"knee", "lower leg"},
    {"forearm", "gun"}, {"shoulder", "shoulder"}, {"arm", "arm"}, {"hand", "hand"},
    {"leg", "leg"}, {"foot", "foot"}, {"feet", "foot"}, {"ankle", "ankle"},
    {"gun", "gun"}, {"cannon", "gun"}, {"launcher", "launcher"}, {"turret", "turret"}, {"root", "root"},
    {"spare", "spare"},
};

void addWords(const std::string& token, std::vector<std::string>* out)
{
    size_t i = 0;
    std::string rest;
    auto flush = [&]() {
        if (rest.empty())
            return;
        // l / r / lu / ll / rl / ru before a known word: side and level
        static const std::map<std::string, std::vector<std::string> > sides = {
            {"l", {"left"}}, {"r", {"right"}}, {"c", {"center"}}, {"lu", {"left", "upper"}},
            {"ll", {"left", "lower"}}, {"ru", {"right", "upper"}}, {"rl", {"right", "lower"}},
            {"ul", {"upper", "left"}}, {"ur", {"upper", "right"}}, {"u", {"upper"}}, {"lt", {"left"}},
            {"rt", {"right"}}, {"ct", {"center", "torso"}}};
        auto it = sides.find(rest);
        if (it != sides.end())
            out->insert(out->end(), it->second.begin(), it->second.end());
        else
            out->push_back(rest);
        rest.clear();
    };
    while (i < token.size()) {
        const Word* hit = nullptr;
        for (const Word& w : kWords)
            if (token.compare(i, strlen(w.text), w.text) == 0 && (!hit || strlen(w.text) > strlen(hit->text)))
                hit = &w;
        if (hit) {
            flush();
            const std::vector<std::string> means = split(hit->means, ' ');
            out->insert(out->end(), means.begin(), means.end());
            i += strlen(hit->text);
        } else {
            rest += token[i++];
        }
    }
    flush();
}

std::vector<std::string> wordsOf(const std::string& name)
{
    std::vector<std::string> out;
    const std::string s = withoutNumber(name);
    std::string token;
    for (size_t i = 0; i <= s.size(); ++i) {
        const unsigned char c = i < s.size() ? (unsigned char)s[i] : 0;
        const bool sep = !isalnum(c);
        const bool camel = i > 0 && isupper(c) && islower((unsigned char)s[i - 1]);
        const bool digit = i > 0 && !token.empty() && (isdigit(c) != 0) != (isdigit((unsigned char)token.back()) != 0);
        if ((sep || camel || digit) && !token.empty()) {
            addWords(token, &out);
            token.clear();
        }
        if (!sep)
            token += char(tolower(c));
    }
    return out;
}

bool has(const std::vector<std::string>& v, const char* w)
{
    return std::find(v.begin(), v.end(), w) != v.end();
}

double wordSimilarity(const std::vector<std::string>& a, const std::vector<std::string>& b)
{
    if (a.empty() || b.empty())
        return 0;
    // left is never right, upper never lower, a weapon point never smoke
    static const char* const apart[][2] = {{"left", "right"}, {"upper", "lower"}, {"front", "back"}};
    for (const auto& p : apart)
        if ((has(a, p[0]) && has(b, p[1]) && !has(a, p[1]) && !has(b, p[0])) ||
            (has(a, p[1]) && has(b, p[0]) && !has(a, p[0]) && !has(b, p[1])))
            return 0;
    // numbers must agree
    auto numbers = [](const std::vector<std::string>& v) {
        std::set<int> n;
        for (const std::string& w : v)
            if (isdigit((unsigned char)w[0]))
                n.insert(atoi(w.c_str()));
        return n;
    };
    if (numbers(a) != numbers(b))
        return 0;
    static const char* const kinds[] = {"weapon", "smoke", "jump", "dust", "sparks", "hit", "light", "spot",
                                        "handle", "cockpit"};
    for (const char* k : kinds)
        if (has(a, k) != has(b, k))
            return 0;
    std::multiset<std::string> sb(b.begin(), b.end());
    double common = 0;
    for (const std::string& w : a) {
        auto it = sb.find(w);
        if (it != sb.end()) {
            common += 1;
            sb.erase(it);
        }
    }
    return 2 * common / double(a.size() + b.size());
}

} // namespace

bool isHelperPart(const std::string& id)
{
    const std::string l = lower(id);
    return startsWith(l, "_pab") || startsWith(l, "los_") || startsWith(l, "spotlight") || startsWith(l, "slcircle");
}

double partNameSimilarity(const std::string& a, const std::string& b)
{
    if (lower(a) == lower(b))
        return 1;
    return wordSimilarity(wordsOf(a), wordsOf(b));
}

std::string partRole(const TglModel& m, size_t i)
{
    const TglNode& n = m.nodes[i];
    const std::string l = lower(n.id);
    if (isHelperPart(n.id) || startsWith(l, "spot_"))
        return "light / helper";
    if (startsWith(l, "weapon"))
        return "weapon point";
    if (startsWith(l, "smoke") || startsWith(l, "sparks") || startsWith(l, "dust") || startsWith(l, "jumpjet") ||
        startsWith(l, "hit"))
        return "effect point";
    if (startsWith(l, "handle"))
        return "animation handle";
    if (n.shape && !n.triangles.empty())
        return "shape";
    for (const TglNode& c : m.nodes)
        if (&c != &n && lower(c.parent) == l)
            return "joint";
    return "point";
}

std::vector<PartInfo> requiredParts(const TglModel& original)
{
    std::vector<PartInfo> out;
    for (size_t i = 0; i < original.nodes.size(); ++i) {
        PartInfo p;
        p.id = original.nodes[i].id;
        p.role = partRole(original, i);
        p.shape = original.nodes[i].shape && !original.nodes[i].triangles.empty();
        out.push_back(p);
    }
    return out;
}

std::vector<int> matchParts(const std::vector<FilePart>& parts, const TglModel& original,
                            const ModelImportOptions& opt, std::vector<std::string>* how,
                            std::vector<std::string>* problems)
{
    std::vector<int> match(parts.size(), -1);
    how->assign(parts.size(), std::string());
    std::vector<bool> taken(original.nodes.size(), false);
    auto assign = [&](size_t file, size_t orig, const char* why) {
        match[file] = int(orig);
        (*how)[file] = why;
        taken[orig] = true;
    };
    std::vector<bool> kept_out(parts.size(), false); // mapped to "-": a new part
    for (const auto& kv : opt.part_map) {
        size_t f = parts.size();
        for (size_t i = 0; i < parts.size() && f == parts.size(); ++i)
            if (parts[i].name == kv.first)
                f = i;
        for (size_t i = 0; i < parts.size() && f == parts.size(); ++i)
            if (lower(parts[i].name) == lower(kv.first))
                f = i;
        if (f == parts.size()) {
            problems->push_back("part map: the file has no part \"" + kv.first + "\"");
            continue;
        }
        if (kv.second == "-" || kv.second.empty()) {
            kept_out[f] = true;
            continue;
        }
        const int o = original.findNode(kv.second);
        if (o < 0) {
            problems->push_back("part map: the original has no part \"" + kv.second + "\"");
            continue;
        }
        if (taken[size_t(o)]) {
            problems->push_back("part map: \"" + kv.second + "\" is used twice");
            continue;
        }
        assign(f, size_t(o), "mapped");
    }
    // the same name: exactly, by letters, without Blender's number
    for (int pass = 0; pass < 3; ++pass)
        for (size_t o = 0; o < original.nodes.size(); ++o)
            for (size_t f = 0; f < parts.size() && !taken[o]; ++f) {
                if (match[f] >= 0 || kept_out[f])
                    continue;
                const std::string &a = parts[f].name, &b = original.nodes[o].id;
                if (pass == 0 ? a == b : pass == 1 ? lower(a) == lower(b) : lower(withoutNumber(a)) == lower(b))
                    assign(f, o, "same name");
            }
    if (!opt.auto_map)
        return match;
    // similar names, best pairs first; geometry goes to parts with geometry
    std::vector<std::vector<std::string> > fw(parts.size()), ow(original.nodes.size());
    for (size_t f = 0; f < parts.size(); ++f)
        if (match[f] < 0 && !kept_out[f])
            fw[f] = wordsOf(parts[f].name);
    for (size_t o = 0; o < original.nodes.size(); ++o)
        if (!taken[o])
            ow[o] = wordsOf(original.nodes[o].id);
    // The words most original parts start with ("bw", "a") are the model's
    // initials, not part of the name.
    std::map<std::string, size_t> shape_prefix;
    size_t shapes = 0;
    for (const TglNode& n : original.nodes)
        if (!n.triangles.empty()) {
            const std::vector<std::string> w = wordsOf(n.id);
            ++shapes;
            if (w.size() > 1 && w[0].size() <= 3)
                ++shape_prefix[w[0]];
        }
    for (auto& w : ow)
        if (w.size() > 1 && shape_prefix.count(w[0]) && shape_prefix[w[0]] * 2 >= shapes && shapes > 1)
            w.erase(w.begin());
    struct Pair {
        double score;
        size_t file, orig;
    };
    std::vector<Pair> pairs;
    for (size_t f = 0; f < parts.size(); ++f)
        for (size_t o = 0; o < original.nodes.size(); ++o) {
            if (fw[f].empty() || ow[o].empty())
                continue;
            const bool oshape = !original.nodes[o].triangles.empty();
            // a joint may be named after its part without saying "joint"
            std::vector<std::string> a = fw[f], b = ow[o];
            if (!parts[f].geometry && !oshape) {
                a.erase(std::remove(a.begin(), a.end(), "joint"), a.end());
                b.erase(std::remove(b.begin(), b.end(), "joint"), b.end());
            }
            const double s = wordSimilarity(a, b);
            if (parts[f].geometry != oshape)
                continue;
            if (s >= 0.66)
                pairs.push_back(Pair{s, f, o});
        }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.score > b.score; });
    for (const Pair& p : pairs)
        if (match[p.file] < 0 && !taken[p.orig])
            assign(p.file, p.orig, "similar name");
    // one part with geometry each: they belong together
    if (parts.size() == 1 && parts[0].geometry && match[0] < 0 && !kept_out[0] && shapes == 1)
        for (size_t o = 0; o < original.nodes.size(); ++o)
            if (!original.nodes[o].triangles.empty() && !taken[o])
                assign(0, o, "similar name");
    return match;
}

// --------------------------------------------------------------- restore

namespace {

// Finds points within a tolerance of a given one.
class PointGrid {
public:
    explicit PointGrid(double eps) : eps_(eps), cell_(eps * 4) {}
    // the class of a point: an earlier point at the same place, or a new one
    int add(const double* p)
    {
        const int have = find(p);
        if (have >= 0)
            return have;
        pts_.insert(pts_.end(), p, p + 3);
        const int id = int(pts_.size() / 3 - 1);
        cells_[key(cellOf(p[0]), cellOf(p[1]), cellOf(p[2]))].push_back(id);
        return id;
    }
    int find(const double* p) const
    {
        const long long c[3] = {cellOf(p[0]), cellOf(p[1]), cellOf(p[2])};
        int best = -1;
        double bd = eps_ * eps_;
        for (long long x = c[0] - 1; x <= c[0] + 1; ++x)
            for (long long y = c[1] - 1; y <= c[1] + 1; ++y)
                for (long long z = c[2] - 1; z <= c[2] + 1; ++z) {
                    auto it = cells_.find(key(x, y, z));
                    if (it == cells_.end())
                        continue;
                    for (int id : it->second) {
                        double d = 0;
                        for (int k = 0; k < 3; ++k) {
                            const double e = pts_[size_t(id) * 3 + size_t(k)] - p[k];
                            d += e * e;
                        }
                        if (d <= bd) {
                            bd = d;
                            best = id;
                        }
                    }
                }
        return best;
    }

private:
    long long cellOf(double v) const { return (long long)std::floor(v / cell_); }
    static uint64_t key(long long x, long long y, long long z)
    {
        return uint64_t(x) * 73856093u ^ uint64_t(y) * 19349663u ^ uint64_t(z) * 83492791u;
    }
    double eps_, cell_;
    std::vector<double> pts_;
    std::unordered_map<uint64_t, std::vector<int> > cells_;
};

bool sameNormal(const float* a, const float* b)
{
    double la = 0, lb = 0, d = 0;
    for (int k = 0; k < 3; ++k) {
        la += double(a[k]) * a[k];
        lb += double(b[k]) * b[k];
        d += double(a[k]) * b[k];
    }
    if (lb < 1e-12 || la < 1e-12)
        return lb < 1e-12; // the original has none: nothing to compare
    return d / std::sqrt(la * lb) > 0.9995;
}

bool sameColour(uint32_t a, uint32_t b, bool alpha)
{
    for (int s = 0; s < (alpha ? 32 : 24); s += 8)
        if (std::abs(int((a >> s) & 255) - int((b >> s) & 255)) > 2)
            return false;
    return true;
}

} // namespace

bool restorePart(const TglNode& o, const LostData& lost, TglNode* n)
{
    const double eps = lost.tolerance;
    auto sameTexture = [&](uint32_t a, uint32_t b) {
        return a == b || (a < lost.same_texture.size() && b < lost.same_texture.size() &&
                          lost.same_texture[a] == lost.same_texture[b]);
    };
    bool same_center = true;
    for (int k = 0; k < 3; ++k)
        same_center = same_center && std::fabs(double(n->center[k]) - o.center[k]) <= eps;
    if (same_center)
        memcpy(n->center, o.center, sizeof(n->center));
    if (n->triangles.empty()) {
        if (!o.triangles.empty())
            return false;
        // a point: which kind of record it is and its unused vertices
        n->shape = o.shape;
        n->vertices = o.vertices;
        n->textures = o.textures;
        return same_center;
    }
    if (o.triangles.empty())
        return false;

    PointGrid grid(eps);
    auto place = [](const TglNode& node, const TglVertex& v, double* p) {
        for (int k = 0; k < 3; ++k)
            p[k] = double(v.pos[k]) + node.center[k];
    };
    std::vector<int> oc(o.vertices.size()), nc(n->vertices.size());
    std::map<int, uint32_t> first_vertex; // place -> an original vertex there
    for (size_t v = 0; v < o.vertices.size(); ++v) {
        double p[3];
        place(o, o.vertices[v], p);
        oc[v] = grid.add(p);
    }
    for (const TglTriangle& t : o.triangles)
        for (uint32_t v : t.v)
            first_vertex.insert(std::make_pair(oc[v], v));
    for (size_t v = 0; v < n->vertices.size(); ++v) {
        double p[3];
        place(*n, n->vertices[v], p);
        nc[v] = grid.find(p);
    }
    auto cornersKey = [](int a, int b, int c) {
        // the same for the three rotations of a triangle
        const std::array<int, 3> r[3] = {{a, b, c}, {b, c, a}, {c, a, b}};
        return *std::min_element(r, r + 3);
    };
    std::map<std::array<int, 3>, std::vector<size_t> > by_corners;
    for (size_t t = 0; t < o.triangles.size(); ++t) {
        const uint32_t* v = o.triangles[t].v;
        by_corners[cornersKey(oc[v[0]], oc[v[1]], oc[v[2]])].push_back(t);
    }
    std::vector<int> tri_of(n->triangles.size(), -1), turn_of(n->triangles.size(), 0);
    std::vector<bool> used(o.triangles.size(), false);
    size_t matched = 0;
    bool unchanged = n->triangles.size() == o.triangles.size() && same_center;
    // twice: identical normals first, so doubled triangles find their own
    for (int pass = 0; pass < 2; ++pass)
        for (size_t t = 0; t < n->triangles.size(); ++t) {
            TglTriangle& tr = n->triangles[t];
            const int c[3] = {nc[tr.v[0]], nc[tr.v[1]], nc[tr.v[2]]};
            if (tri_of[t] >= 0 || c[0] < 0 || c[1] < 0 || c[2] < 0)
                continue;
            auto it = by_corners.find(cornersKey(c[0], c[1], c[2]));
            if (it == by_corners.end())
                continue;
            for (size_t cand : it->second) {
                const TglTriangle& ot = o.triangles[cand];
                if (used[cand] || (!lost.textures && !sameTexture(ot.texture, tr.texture)))
                    continue;
                int rot = -1;
                bool normals = true;
                for (int r = 0; r < 3 && rot < 0; ++r) {
                    bool ok = true;
                    normals = true;
                    for (int k = 0; k < 3 && ok; ++k) {
                        const int j = (k + r) % 3; // original corner of our corner k
                        ok = oc[ot.v[j]] == c[k];
                        for (int e = 0; e < 2 && ok && !lost.uv; ++e)
                            ok = std::fabs(ot.uv[j * 2 + e] - tr.uv[k * 2 + e]) <=
                                 2e-4 * std::max(1.0f, std::fabs(ot.uv[j * 2 + e]));
                        normals = normals && (lost.normals || sameNormal(n->vertices[tr.v[k]].normal,
                                                                         o.vertices[ot.v[j]].normal));
                    }
                    if (ok)
                        rot = r;
                }
                if (rot < 0 || (pass == 0 && !normals))
                    continue;
                tri_of[t] = int(cand);
                turn_of[t] = rot;
                used[cand] = true;
                ++matched;
                unchanged = unchanged && normals;
                break;
            }
        }
    unchanged = unchanged && matched == o.triangles.size();
    if (unchanged && !lost.colours)
        for (size_t t = 0; t < n->triangles.size() && unchanged; ++t)
            for (int k = 0; k < 3; ++k)
                unchanged = unchanged &&
                            sameColour(n->vertices[n->triangles[t].v[k]].argb,
                                       o.vertices[o.triangles[size_t(tri_of[t])].v[(k + turn_of[t]) % 3]].argb,
                                       !lost.alpha);
    if (unchanged) {
        n->shape = o.shape;
        n->vertices = o.vertices;
        n->triangles = o.triangles;
        n->textures = o.textures;
        return true;
    }

    // Changed: what still matches keeps its flags, texture coordinates,
    // colours and face normals; new triangles get the part's usual flags.
    std::map<uint32_t, size_t> flag_count;
    for (const TglTriangle& t : o.triangles)
        ++flag_count[t.flags];
    uint32_t usual = 0;
    size_t most = 0;
    for (const auto& kv : flag_count)
        if (kv.second > most) {
            usual = kv.first;
            most = kv.second;
        }
    for (size_t t = 0; t < n->triangles.size(); ++t) {
        TglTriangle& tr = n->triangles[t];
        if (tri_of[t] < 0) {
            if (!tr.flags)
                tr.flags = usual;
            continue;
        }
        const TglTriangle& ot = o.triangles[size_t(tri_of[t])];
        tr.flags = ot.flags;
        tr.texture = ot.texture;
        for (int k = 0; k < 3; ++k) {
            const int j = (k + turn_of[t]) % 3;
            tr.uv[k * 2] = ot.uv[j * 2];
            tr.uv[k * 2 + 1] = ot.uv[j * 2 + 1];
        }
        memcpy(tr.normal, ot.normal, sizeof(tr.normal));
    }
    for (size_t v = 0; v < n->vertices.size(); ++v) {
        auto it = nc[v] >= 0 ? first_vertex.find(nc[v]) : first_vertex.end();
        if (it == first_vertex.end()) {
            if (lost.colours)
                n->vertices[v].argb = o.vertices[o.triangles[0].v[0]].argb;
            continue;
        }
        const TglVertex& ov = o.vertices[it->second];
        if (lost.colours)
            n->vertices[v].argb = ov.argb;
        else if (lost.alpha)
            n->vertices[v].argb = (n->vertices[v].argb & 0xFFFFFF) | (ov.argb & 0xFF000000u);
        if (lost.normals)
            memcpy(n->vertices[v].normal, ov.normal, sizeof(ov.normal));
    }
    return false;
}

} // namespace mc2mk
