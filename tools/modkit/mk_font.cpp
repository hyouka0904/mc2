// SPDX-License-Identifier: GPL-3.0-only
#include "mk_font.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mc2mk {

const GlyphMetrics* BitmapFont::find(uint32_t cp) const
{
    if (cp >= first && cp - first < glyphs.size())
        return glyphs[cp - first].valid ? &glyphs[cp - first] : nullptr;
    auto it = std::lower_bound(unicode.begin(), unicode.end(), cp,
                               [](const std::pair<uint32_t, GlyphMetrics>& a, uint32_t b) { return a.first < b; });
    return it != unicode.end() && it->first == cp ? &it->second : nullptr;
}

bool BitmapFont::has(uint32_t cp) const
{
    return find(cp) != nullptr;
}

static GlyphMetrics readMetrics(Reader& r)
{
    GlyphMetrics m;
    m.minx = (int32_t)r.u32();
    m.maxx = (int32_t)r.u32();
    m.miny = (int32_t)r.u32();
    m.maxy = (int32_t)r.u32();
    m.advance = (int32_t)r.u32();
    m.valid = r.u32();
    m.u = r.u32();
    m.v = r.u32();
    return m;
}

static void writeMetrics(Writer& w, const GlyphMetrics& m)
{
    w.u32((uint32_t)m.minx);
    w.u32((uint32_t)m.maxx);
    w.u32((uint32_t)m.miny);
    w.u32((uint32_t)m.maxy);
    w.u32((uint32_t)m.advance);
    w.u32(m.valid);
    w.u32(m.u);
    w.u32(m.v);
}

bool parseGlyphFile(const Bytes& data, BitmapFont* out, std::string* error)
{
    Reader r(data);
    const uint32_t count = r.u32();
    out->first = r.u32();
    out->max_advance = r.u32();
    out->ascent = r.u32();
    out->line_skip = r.u32();
    if (!r.ok || count > 65536 || r.left() < size_t(count) * 32) {
        if (error)
            *error = "not a .glyph file";
        return false;
    }
    out->glyphs.clear();
    for (uint32_t i = 0; i < count; ++i)
        out->glyphs.push_back(readMetrics(r));
    out->unicode.clear();
    char magic[4];
    if (r.left() >= 8 && r.read(magic, 4) && !memcmp(magic, "MCU1", 4)) {
        const uint32_t n = r.u32();
        uint32_t prev = 0;
        for (uint32_t i = 0; i < n && r.ok; ++i) {
            const uint32_t cp = r.u32();
            const GlyphMetrics m = readMetrics(r);
            if (!r.ok || cp <= prev || cp > 0x10FFFF) {
                out->unicode.clear();
                break;
            }
            out->unicode.push_back(std::make_pair(cp, m));
            prev = cp;
        }
    }
    return true;
}

Bytes writeGlyphFile(const BitmapFont& font)
{
    Writer w;
    w.u32((uint32_t)font.glyphs.size());
    w.u32(font.first);
    w.u32(font.max_advance);
    w.u32(font.ascent);
    w.u32(font.line_skip);
    for (const GlyphMetrics& m : font.glyphs)
        writeMetrics(w, m);
    if (!font.unicode.empty()) {
        w.put("MCU1", 4);
        w.u32((uint32_t)font.unicode.size());
        for (const auto& g : font.unicode) {
            w.u32(g.first);
            writeMetrics(w, g.second);
        }
    }
    return w.data;
}

std::vector<uint32_t> charactersOf(const std::string& s)
{
    std::vector<uint32_t> out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        uint32_t cp;
        int n;
        if (c < 0x80) {
            cp = c;
            n = 1;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1F;
            n = 2;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0F;
            n = 3;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07;
            n = 4;
        } else {
            ++i;
            continue;
        }
        if (i + n > s.size())
            break;
        for (int k = 1; k < n; ++k)
            cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n;
        if (cp > 254 && cp <= 0x10FFFF && cp != 0xFEFF)
            out.push_back(cp);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// --------------------------------------------------------------- baking

namespace {
struct TtfInit {
    bool ok;
    TtfInit() : ok(TTF_Init()) {}
};

struct Raster {
    uint32_t cp = 0;
    GlyphMetrics m;
    int w = 0, h = 0;
    Bytes alpha; // w*h coverage of the metric box
};

bool ttfReady(std::string* error)
{
    static TtfInit init;
    if (!init.ok && error)
        *error = std::string("font: ") + SDL_GetError();
    return init.ok;
}

TTF_Font* openFont(const std::string& path, int size, int face, std::string* error)
{
    SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetStringProperty(p, TTF_PROP_FONT_CREATE_FILENAME_STRING, path.c_str());
    SDL_SetFloatProperty(p, TTF_PROP_FONT_CREATE_SIZE_FLOAT, (float)size);
    SDL_SetNumberProperty(p, TTF_PROP_FONT_CREATE_FACE_NUMBER, face);
    TTF_Font* f = TTF_OpenFontWithProperties(p);
    SDL_DestroyProperties(p);
    if (!f && error)
        *error = "font: cannot open " + path + ": " + SDL_GetError();
    return f;
}

// Renders one glyph and cuts out its metric box. The rendered surface is
// placed by its tight alpha bounds, which start at (minx, ascent - maxy).
bool rasterize(TTF_Font* font, uint32_t cp, bool boost, Raster* out)
{
    if (!TTF_FontHasGlyph(font, cp))
        return false;
    GlyphMetrics& m = out->m;
    if (!TTF_GetGlyphMetrics(font, cp, &m.minx, &m.maxx, &m.miny, &m.maxy, &m.advance))
        return false;
    out->cp = cp;
    m.valid = 1;
    out->w = std::max(0, m.maxx - m.minx);
    out->h = std::max(0, m.maxy - m.miny);
    out->alpha.assign(size_t(out->w) * out->h, 0);
    if (!out->w || !out->h)
        return true; // space
    const SDL_Color white = {255, 255, 255, 255};
    SDL_Surface* s = TTF_RenderGlyph_Blended(font, cp, white);
    if (!s)
        return true;
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c)
        return true;
    int x0 = c->w, y0 = c->h;
    for (int y = 0; y < c->h; ++y)
        for (int x = 0; x < c->w; ++x)
            if (((const uint8_t*)c->pixels)[size_t(y) * c->pitch + x * 4 + 3]) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
            }
    static uint8_t curve[256];
    static bool curve_ready = false;
    if (!curve_ready) {
        // Small CJK glyphs have strokes between pixels: strengthen partial
        // coverage (as scripts/build_language_pack.py does).
        for (int a = 0; a < 256; ++a)
            curve[a] = (uint8_t)std::lround(255.0 * std::pow(a / 255.0, 0.72));
        curve_ready = true;
    }
    for (int y = 0; y < out->h; ++y)
        for (int x = 0; x < out->w; ++x) {
            const int sx = x0 + x, sy = y0 + y;
            if (sx < c->w && sy < c->h) {
                uint8_t a = ((const uint8_t*)c->pixels)[size_t(sy) * c->pitch + sx * 4 + 3];
                out->alpha[size_t(y) * out->w + x] = boost ? curve[a] : a;
            }
        }
    SDL_DestroySurface(c);
    return true;
}

// Appends rasters below the existing atlas, as wide as needed (512..2048).
bool place(BitmapFont* font, std::vector<Raster>& rasters, std::string* error)
{
    if (rasters.empty())
        return true;
    int pitch_x = 1, pitch_y = 1, margin_x = 2;
    for (const Raster& r : rasters) {
        pitch_x = std::max(pitch_x, r.w + 2);
        pitch_y = std::max(pitch_y, r.h + 2);
    }
    const Image old = font->atlas;
    int width = 0, columns = 0, used = 0;
    for (int w : {256, 512, 1024, 2048}) {
        if (w < old.w)
            continue;
        columns = std::max(1, (w - margin_x) / pitch_x);
        const int rows = int((rasters.size() + columns - 1) / columns);
        used = old.h + rows * pitch_y;
        width = w;
        if (used <= 2048)
            break;
    }
    if (used > 2048 || !width) {
        if (error)
            *error = "font: too many characters for one 2048x2048 atlas; use a smaller size or fewer characters";
        return false;
    }
    int height = 1;
    while (height < used)
        height <<= 1;
    Image atlas;
    atlas.w = width;
    atlas.h = height;
    atlas.rgba.assign(size_t(width) * height * 4, 0);
    for (int y = 0; y < old.h; ++y)
        memcpy(&atlas.rgba[size_t(y) * width * 4], &old.rgba[size_t(y) * old.w * 4], size_t(old.w) * 4);
    for (size_t i = 0; i < rasters.size(); ++i) {
        Raster& r = rasters[i];
        const int x = margin_x + int(i % columns) * pitch_x;
        const int y = old.h + int(i / columns) * pitch_y;
        for (int yy = 0; yy < r.h; ++yy)
            for (int xx = 0; xx < r.w; ++xx) {
                const uint8_t a = r.alpha[size_t(yy) * r.w + xx];
                uint8_t* d = &atlas.rgba[(size_t(y + yy) * width + x + xx) * 4];
                d[0] = d[1] = d[2] = d[3] = a;
            }
        r.m.u = uint32_t(x - r.m.minx);
        r.m.v = uint32_t(y - int(font->ascent) + r.m.maxy);
    }
    font->atlas = atlas;
    return true;
}

void addUnicode(BitmapFont* font, const std::vector<Raster>& rasters)
{
    for (const Raster& r : rasters)
        font->unicode.push_back(std::make_pair(r.cp, r.m));
    std::sort(font->unicode.begin(), font->unicode.end(),
              [](const std::pair<uint32_t, GlyphMetrics>& a, const std::pair<uint32_t, GlyphMetrics>& b) {
                  return a.first < b.first;
              });
}
} // namespace

bool bakeFont(const std::string& ttf_path, int size, int face, const std::vector<uint32_t>& extra, BitmapFont* out,
              std::string* error)
{
    if (size < 6 || size > 99) {
        if (error)
            *error = "font: size must be 6..99 pixels";
        return false;
    }
    if (!ttfReady(error))
        return false;
    TTF_Font* font = openFont(ttf_path, size, face, error);
    if (!font)
        return false;
    *out = BitmapFont();
    out->first = 32;
    out->ascent = (uint32_t)TTF_GetFontAscent(font);
    out->line_skip = (uint32_t)TTF_GetFontLineSkip(font);
    out->glyphs.resize(255 - 32);
    std::vector<Raster> base;
    for (uint32_t cp = 32; cp < 255; ++cp) {
        Raster r;
        if (rasterize(font, cp, false, &r)) {
            out->max_advance = std::max<uint32_t>(out->max_advance, (uint32_t)std::max(0, r.m.advance));
            base.push_back(r);
        }
    }
    bool ok = place(out, base, error);
    for (const Raster& r : base)
        out->glyphs[r.cp - 32] = r.m;
    if (ok && !extra.empty()) {
        std::vector<Raster> more;
        for (uint32_t cp : extra) {
            Raster r;
            if (cp > 254 && rasterize(font, cp, size <= 20, &r))
                more.push_back(r);
        }
        ok = place(out, more, error);
        addUnicode(out, more);
    }
    TTF_CloseFont(font);
    return ok;
}

bool extendFont(const BitmapFont& original, const std::string& ttf_path, int face, const std::vector<uint32_t>& extra,
                BitmapFont* out, std::vector<uint32_t>* missing, std::string* error)
{
    if (!ttfReady(error))
        return false;
    if (!original.line_skip || original.atlas.empty()) {
        if (error)
            *error = "font: the original font has no line height or atlas";
        return false;
    }
    const int size = std::max(7, int(original.line_skip) - 2);
    TTF_Font* font = openFont(ttf_path, size, face, error);
    if (!font)
        return false;
    *out = original;
    std::vector<Raster> more;
    for (uint32_t cp : extra) {
        if (original.has(cp))
            continue;
        Raster r;
        if (rasterize(font, cp, original.line_skip <= 20, &r))
            more.push_back(r);
        else if (missing)
            missing->push_back(cp);
    }
    TTF_CloseFont(font);
    if (!place(out, more, error))
        return false;
    addUnicode(out, more);
    return true;
}

Image renderText(const BitmapFont& font, const std::string& utf8, uint32_t rgba)
{
    std::vector<uint32_t> cps;
    for (size_t i = 0; i < utf8.size();) {
        const unsigned char c = (unsigned char)utf8[i];
        int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
        uint32_t cp = n == 1 ? c : (c & (0x7F >> n));
        for (int k = 1; k < n && i + k < utf8.size(); ++k)
            cp = (cp << 6) | ((unsigned char)utf8[i + k] & 0x3F);
        // Latin-1 text: the game's strings are single-byte for codes < 255
        cps.push_back(cp);
        i += n;
    }
    int width = 0;
    for (uint32_t cp : cps)
        if (const GlyphMetrics* m = font.find(cp))
            width += m->advance;
    Image out;
    out.w = std::max(1, width + 2);
    out.h = std::max(1, int(font.line_skip));
    out.rgba.assign(size_t(out.w) * out.h * 4, 0);
    const uint8_t cr = uint8_t(rgba >> 24), cg = uint8_t(rgba >> 16), cb = uint8_t(rgba >> 8);
    int x = 1;
    for (uint32_t cp : cps) {
        const GlyphMetrics* m = font.find(cp);
        if (!m)
            continue;
        const int ox = m->minx, oy = int(font.ascent) - m->maxy;
        const int w = m->maxx - m->minx, h = m->maxy - m->miny;
        for (int yy = 0; yy < h; ++yy)
            for (int xx = 0; xx < w; ++xx) {
                const int su = int(m->u) + ox + xx, sv = int(m->v) + oy + yy;
                const int dx = x + ox + xx, dy = oy + yy;
                if (su < 0 || sv < 0 || su >= font.atlas.w || sv >= font.atlas.h || dx < 0 || dy < 0 ||
                    dx >= out.w || dy >= out.h)
                    continue;
                const uint8_t a = font.atlas.rgba[(size_t(sv) * font.atlas.w + su) * 4];
                uint8_t* d = &out.rgba[(size_t(dy) * out.w + dx) * 4];
                if (a > d[3]) {
                    d[0] = cr;
                    d[1] = cg;
                    d[2] = cb;
                    d[3] = a;
                }
            }
        x += m->advance;
    }
    return out;
}

bool loadFont(const std::string& glyph_path, BitmapFont* out, std::string* error)
{
    Bytes g, b;
    if (!readFile(glyph_path, &g, error) || !parseGlyphFile(g, out, error))
        return false;
    if (!readFile(replaceExtension(glyph_path, ".bmp"), &b, error))
        return false;
    return decodeBmp(b, &out->atlas, error);
}

bool saveFont(const std::string& glyph_path, const BitmapFont& font, std::string* error)
{
    return writeFile(glyph_path, writeGlyphFile(font), error) &&
           writeFile(replaceExtension(glyph_path, ".bmp"), encodeBmp(font.atlas), error);
}

} // namespace mc2mk
