// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_FONT_H
#define MC2_MK_FONT_H

// Bitmap fonts (F4): a .glyph metrics file plus a .bmp atlas, as read by
// GameOS/gameos/gos_font.cpp.
//
// .glyph: u32 count, u32 first code, u32 max advance, u32 ascent,
// u32 line skip, count * {i32 minx, maxx, miny, maxy, advance; u32 valid,
// u, v}; then optionally "MCU1", u32 n and n sorted {u32 codepoint, metrics}
// for characters beyond the first table (Chinese and so on).
//
// The game draws the atlas rectangle at (u + minx, v + ascent - maxy) of size
// (maxx - minx) x (maxy - miny) and uses the red channel as coverage.

#include "mk_image.h"

namespace mc2mk {

struct GlyphMetrics {
    int32_t minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
    uint32_t valid = 0, u = 0, v = 0;
};

struct BitmapFont {
    uint32_t first = 32;
    uint32_t max_advance = 0, ascent = 0, line_skip = 0;
    std::vector<GlyphMetrics> glyphs;                         // codes first..first+n-1
    std::vector<std::pair<uint32_t, GlyphMetrics> > unicode;  // sorted by codepoint
    Image atlas;

    const GlyphMetrics* find(uint32_t codepoint) const;
    bool has(uint32_t codepoint) const;
};

bool parseGlyphFile(const Bytes& data, BitmapFont* out, std::string* error);
Bytes writeGlyphFile(const BitmapFont& font);

// A new font from a TrueType/OpenType file: the game's 223 base characters
// (32..254) like tools/text_tool, plus `extra` codepoints in the Unicode
// table. `size` is the pixel size; `face` selects a face in a .ttc.
bool bakeFont(const std::string& ttf_path, int size, int face, const std::vector<uint32_t>& extra, BitmapFont* out,
              std::string* error);

// Adds `extra` codepoints to an existing game font, keeping its atlas and
// metrics (how localization/zh-TW/fonts are made). The font file is sized to
// the original line height. Characters the font already has are skipped.
bool extendFont(const BitmapFont& original, const std::string& ttf_path, int face, const std::vector<uint32_t>& extra,
                BitmapFont* out, std::vector<uint32_t>* missing, std::string* error);

// Every codepoint above 254 in a UTF-8 text (deduplicated, sorted).
std::vector<uint32_t> charactersOf(const std::string& utf8);

// Renders a line of UTF-8 text with the font the way the game does (white on
// transparent), for previews.
Image renderText(const BitmapFont& font, const std::string& utf8, uint32_t rgba = 0xFFFFFFFF);

bool loadFont(const std::string& glyph_path, BitmapFont* out, std::string* error); // reads .glyph + .bmp
bool saveFont(const std::string& glyph_path, const BitmapFont& font, std::string* error);

} // namespace mc2mk

#endif
