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
//   Imports also read .jpg/.jpeg, .psd (the flattened image Photoshop,
//   Krita and GIMP save with it), .gif, .webp and .dds (uncompressed or
//   BC1-BC3); exports can also write .psd (one flattened image).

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

enum class ImageFormat { Unknown, Tga, Txm, Bmp, Png, Jpg, Psd, Gif, Webp, Dds };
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
bool decodeStb(const Bytes& data, Image* out, const char* what, std::string* error); // jpg, psd, gif
bool decodeWebp(const Bytes& data, Image* out, std::string* error);
bool decodeDds(const Bytes& data, Image* out, std::string* error);
Bytes encodePsd(const Image& img);
bool webpSupported();

// Extensions an import can read / an export can write, for file dialogs.
std::vector<std::string> importImageExtensions();
std::vector<std::string> exportImageExtensions(); // .png, .tga, .psd, .bmp

// By file extension. `like` is the original game file, if any: TGA layout
// and sizes are taken from it.
bool decodeImage(const std::string& path_for_format, const Bytes& data, Image* out, std::string* error);
// The same, but the content decides when it is a known kind (pictures inside
// or next to models often have a wrong or no extension).
bool decodeAnyImage(const std::string& path, const Bytes& data, Image* out, std::string* error);
bool encodeImage(const std::string& path_for_format, const Image& img, const Bytes* like, Bytes* out,
                 std::string* error);

// Checks a replacement against the original: power-of-two sizes when the
// original has them, txm tiles square. Returns problems (empty = fine);
// `warnings` gets non-fatal notes such as a different size.
std::vector<std::string> checkReplacement(const std::string& game_path, const Image& original, const Image& repl,
                                          std::vector<std::string>* warnings);

bool isPowerOfTwo(int v);
Image scaled(const Image& img, int w, int h); // nearest neighbour, for previews
Image resized(const Image& img, int w, int h); // filtered (area average / bilinear)

// Makes an imported picture usable as a game texture: sizes that are not
// powers of two are rounded to the nearest power of two (when the original
// has power-of-two sizes or there is no original), and textures larger than
// `max_size` are shrunk. Each change is described in `notes`.
Image fitTexture(const Image& img, const Image* original, std::vector<std::string>* notes, int max_size = 1024);

// Sizes a new picture for the game file it becomes: terrain tiles (.txm)
// keep theirs, font atlases are left alone, other textures use fitTexture.
Image fitForGame(const std::string& game_path, const Image& img, const Image* original,
                 std::vector<std::string>* notes);

} // namespace mc2mk

#endif
