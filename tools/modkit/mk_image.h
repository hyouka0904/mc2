// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_IMAGE_H
#define MC2_MK_IMAGE_H

// Texture and interface image conversion (F2).
//
//   .tga  Truevision: types 2 (true colour), 3 (grey), 10/11 (RLE), 24 or 32
//         bits, either origin. Header fields, the image ID and anything after
//         the pixels are kept, so an unchanged image is written back byte for
//         byte.
//   .txm  terrain tiles: a zlib stream of N*N 32-bit BGRA pixels (N = 64 in
//         the game, smaller for mip levels).
//   .bmp  font atlases (written by SDL).
//   .png  the exchange format for GIMP, Photoshop, Krita...

#include "mk_util.h"

namespace mc2mk {

struct Image {
    int w = 0, h = 0;
    Bytes rgba; // w*h*4, top row first
    bool empty() const { return w <= 0 || h <= 0; }
    bool hasAlpha() const; // any alpha below 255
};

// Layout details of a TGA file, used to write a replacement the same way.
struct TgaInfo {
    uint8_t type = 2;     // 2, 3, 10, 11
    uint8_t bpp = 32;     // 8, 24, 32
    uint8_t desc = 8;     // alpha bits | 0x20 top-left origin
    Bytes id;             // image ID field
    Bytes header;         // the 18 header bytes as read (colour map fields etc.)
    Bytes trailer;        // bytes after the pixel data (footer, extensions)
    bool valid = false;
};

enum class ImageFormat { Unknown, Tga, Txm, Bmp, Png };
ImageFormat imageFormatOf(const std::string& path);

bool decodeTga(const Bytes& data, Image* out, TgaInfo* info, std::string* error);
// `like` gives type, depth, origin and the extra fields; without it a
// 32-bit (24-bit when fully opaque) bottom-up uncompressed file is written.
Bytes encodeTga(const Image& img, const TgaInfo* like = nullptr);

bool decodeTxm(const Bytes& data, Image* out, std::string* error);
Bytes encodeTxm(const Image& img);

bool decodePng(const Bytes& data, Image* out, std::string* error);
Bytes encodePng(const Image& img);
bool decodeBmp(const Bytes& data, Image* out, std::string* error);
Bytes encodeBmp(const Image& img);

// By file extension. `like` is the original game file, if any: TGA layout
// and sizes are taken from it.
bool decodeImage(const std::string& path_for_format, const Bytes& data, Image* out, std::string* error);
bool encodeImage(const std::string& path_for_format, const Image& img, const Bytes* like, Bytes* out,
                 std::string* error);

// Checks a replacement against the original: power-of-two sizes when the
// original has them, txm tiles square. Returns problems (empty = fine);
// `warnings` gets non-fatal notes such as a different size.
std::vector<std::string> checkReplacement(const std::string& game_path, const Image& original, const Image& repl,
                                          std::vector<std::string>* warnings);

bool isPowerOfTwo(int v);
Image scaled(const Image& img, int w, int h); // nearest neighbour, for previews

} // namespace mc2mk

#endif
