// SPDX-License-Identifier: GPL-3.0-only
#include "mk_image.h"

#include <SDL3/SDL.h>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PSD
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#if MC2_MODKIT_WEBP
#include "src/webp/decode.h"
#endif

#include <algorithm>

#include <cmath>
#include <cstring>

namespace mc2mk {

bool Image::hasAlpha() const
{
    for (size_t i = 3; i < rgba.size(); i += 4)
        if (rgba[i] != 255)
            return true;
    return false;
}

bool isPowerOfTwo(int v)
{
    return v > 0 && (v & (v - 1)) == 0;
}

ImageFormat imageFormatOf(const std::string& path)
{
    const std::string e = extension(path);
    if (e == ".tga")
        return ImageFormat::Tga;
    if (e == ".txm")
        return ImageFormat::Txm;
    if (e == ".bmp")
        return ImageFormat::Bmp;
    if (e == ".png")
        return ImageFormat::Png;
    if (e == ".jpg" || e == ".jpeg")
        return ImageFormat::Jpg;
    if (e == ".psd")
        return ImageFormat::Psd;
    if (e == ".gif")
        return ImageFormat::Gif;
    if (e == ".webp")
        return ImageFormat::Webp;
    if (e == ".dds")
        return ImageFormat::Dds;
    return ImageFormat::Unknown;
}

// ------------------------------------------------------------------- TGA

bool decodeTga(const Bytes& data, Image* out, TgaInfo* info, std::string* error)
{
    auto fail = [&](const char* why) {
        if (error)
            *error = std::string("TGA: ") + why;
        return false;
    };
    if (data.size() < 18)
        return fail("file too short");
    const uint8_t idlen = data[0], cmap = data[1], type = data[2];
    const int w = data[12] | data[13] << 8, h = data[14] | data[15] << 8;
    const uint8_t bpp = data[16], desc = data[17];
    if (cmap != 0 || (type != 2 && type != 3 && type != 10 && type != 11))
        return fail("only true colour and grey images are supported");
    const bool grey = (type == 3 || type == 11);
    if ((grey && bpp != 8) || (!grey && bpp != 24 && bpp != 32))
        return fail("unsupported bit depth");
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384)
        return fail("bad size");
    const size_t bytespp = bpp / 8, n = size_t(w) * h;
    size_t pos = 18 + idlen;
    if (pos > data.size())
        return fail("file too short");

    Bytes raw(n * bytespp);
    if (type == 2 || type == 3) {
        if (pos + raw.size() > data.size())
            return fail("pixel data truncated");
        memcpy(raw.data(), &data[pos], raw.size());
        pos += raw.size();
    } else {
        size_t px = 0;
        while (px < n) {
            if (pos >= data.size())
                return fail("RLE data truncated");
            const uint8_t c = data[pos++];
            const size_t count = (c & 0x7F) + 1;
            if (px + count > n)
                return fail("RLE run past the end");
            if (c & 0x80) {
                if (pos + bytespp > data.size())
                    return fail("RLE data truncated");
                for (size_t k = 0; k < count; ++k)
                    memcpy(&raw[(px + k) * bytespp], &data[pos], bytespp);
                pos += bytespp;
            } else {
                if (pos + count * bytespp > data.size())
                    return fail("RLE data truncated");
                memcpy(&raw[px * bytespp], &data[pos], count * bytespp);
                pos += count * bytespp;
            }
            px += count;
        }
    }

    out->w = w;
    out->h = h;
    out->rgba.assign(n * 4, 255);
    const bool top = (desc & 0x20) != 0, right = (desc & 0x10) != 0;
    for (int y = 0; y < h; ++y) {
        const int sy = top ? y : h - 1 - y;
        for (int x = 0; x < w; ++x) {
            const int sx = right ? w - 1 - x : x;
            const uint8_t* s = &raw[(size_t(sy) * w + sx) * bytespp];
            uint8_t* d = &out->rgba[(size_t(y) * w + x) * 4];
            if (grey) {
                d[0] = d[1] = d[2] = s[0];
            } else {
                d[0] = s[2];
                d[1] = s[1];
                d[2] = s[0];
                if (bytespp == 4)
                    d[3] = s[3];
            }
        }
    }
    if (info) {
        info->type = type;
        info->bpp = bpp;
        info->desc = desc;
        info->id.assign(data.begin() + 18, data.begin() + 18 + idlen);
        info->header.assign(data.begin(), data.begin() + 18);
        info->trailer.assign(data.begin() + pos, data.end());
        info->valid = true;
    }
    return true;
}

static void putRle(Bytes* out, const Bytes& raw, size_t n, size_t bpp)
{
    size_t i = 0;
    while (i < n) {
        // run of identical pixels?
        size_t run = 1;
        while (i + run < n && run < 128 && !memcmp(&raw[(i + run) * bpp], &raw[i * bpp], bpp))
            ++run;
        if (run >= 2) {
            out->push_back(uint8_t(0x80 | (run - 1)));
            out->insert(out->end(), &raw[i * bpp], &raw[i * bpp] + bpp);
            i += run;
            continue;
        }
        size_t lit = 1;
        while (i + lit < n && lit < 128 &&
               !(i + lit + 1 < n && !memcmp(&raw[(i + lit) * bpp], &raw[(i + lit + 1) * bpp], bpp)))
            ++lit;
        out->push_back(uint8_t(lit - 1));
        out->insert(out->end(), &raw[i * bpp], &raw[i * bpp] + lit * bpp);
        i += lit;
    }
}

Bytes encodeTga(const Image& img, const TgaInfo* like)
{
    TgaInfo def;
    if (!like || !like->valid) {
        def.bpp = img.hasAlpha() ? 32 : 24;
        def.desc = def.bpp == 32 ? 8 : 0;
        like = &def;
    }
    const bool grey = like->type == 3 || like->type == 11;
    const bool rle = like->type == 10 || like->type == 11;
    uint8_t bpp = grey ? 8 : like->bpp;
    uint8_t desc = like->desc;
    // A replacement with transparency must not lose it.
    if (!grey && bpp == 24 && img.hasAlpha()) {
        bpp = 32;
        desc = uint8_t((desc & 0xF0) | 8);
    }
    const size_t bytespp = bpp / 8, n = size_t(img.w) * img.h;
    Bytes raw(n * bytespp);
    const bool top = (desc & 0x20) != 0, right = (desc & 0x10) != 0;
    for (int y = 0; y < img.h; ++y) {
        const int dy = top ? y : img.h - 1 - y;
        for (int x = 0; x < img.w; ++x) {
            const int dx = right ? img.w - 1 - x : x;
            const uint8_t* s = &img.rgba[(size_t(y) * img.w + x) * 4];
            uint8_t* d = &raw[(size_t(dy) * img.w + dx) * bytespp];
            if (grey) {
                d[0] = s[0];
            } else {
                d[0] = s[2];
                d[1] = s[1];
                d[2] = s[0];
                if (bytespp == 4)
                    d[3] = s[3];
            }
        }
    }
    Bytes out(18, 0);
    if (like->header.size() == 18)
        memcpy(out.data(), like->header.data(), 18);
    out[0] = uint8_t(like->id.size());
    out[1] = 0;
    out[2] = like->type == 0 ? 2 : (grey ? (rle ? 11 : 3) : (rle ? 10 : 2));
    out[12] = uint8_t(img.w);
    out[13] = uint8_t(img.w >> 8);
    out[14] = uint8_t(img.h);
    out[15] = uint8_t(img.h >> 8);
    out[16] = bpp;
    out[17] = desc;
    out.insert(out.end(), like->id.begin(), like->id.end());
    if (rle)
        putRle(&out, raw, n, bytespp);
    else
        out.insert(out.end(), raw.begin(), raw.end());
    out.insert(out.end(), like->trailer.begin(), like->trailer.end());
    return out;
}

// ------------------------------------------------------------------- TXM

bool decodeTxm(const Bytes& data, Image* out, std::string* error)
{
    Bytes raw;
    if (!inflateZlib(data.data(), data.size(), &raw)) {
        if (error)
            *error = "TXM: not a zlib stream";
        return false;
    }
    const int side = (int)std::lround(std::sqrt(double(raw.size() / 4)));
    if (side <= 0 || size_t(side) * side * 4 != raw.size()) {
        if (error)
            *error = "TXM: pixel data is not a square tile";
        return false;
    }
    out->w = out->h = side;
    out->rgba.resize(raw.size());
    for (size_t i = 0; i < raw.size(); i += 4) {
        out->rgba[i + 0] = raw[i + 2];
        out->rgba[i + 1] = raw[i + 1];
        out->rgba[i + 2] = raw[i + 0];
        out->rgba[i + 3] = raw[i + 3];
    }
    return true;
}

Bytes encodeTxm(const Image& img)
{
    Bytes raw(img.rgba.size());
    for (size_t i = 0; i < raw.size(); i += 4) {
        raw[i + 0] = img.rgba[i + 2];
        raw[i + 1] = img.rgba[i + 1];
        raw[i + 2] = img.rgba[i + 0];
        raw[i + 3] = img.rgba[i + 3];
    }
    return deflateZlib(raw.data(), raw.size());
}

// ------------------------------------------------------------ PNG / BMP

static bool fromSurface(SDL_Surface* s, Image* out, const char* what, std::string* error)
{
    if (!s) {
        if (error)
            *error = std::string(what) + ": " + SDL_GetError();
        return false;
    }
    SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) {
        if (error)
            *error = std::string(what) + ": " + SDL_GetError();
        return false;
    }
    out->w = c->w;
    out->h = c->h;
    out->rgba.resize(size_t(c->w) * c->h * 4);
    for (int y = 0; y < c->h; ++y)
        memcpy(&out->rgba[size_t(y) * c->w * 4], (const uint8_t*)c->pixels + size_t(y) * c->pitch, size_t(c->w) * 4);
    SDL_DestroySurface(c);
    return true;
}

static SDL_Surface* toSurface(const Image& img, SDL_PixelFormat fmt)
{
    SDL_Surface* s = SDL_CreateSurfaceFrom(img.w, img.h, SDL_PIXELFORMAT_RGBA32, (void*)img.rgba.data(), img.w * 4);
    if (!s || fmt == SDL_PIXELFORMAT_RGBA32)
        return s;
    SDL_Surface* c = SDL_ConvertSurface(s, fmt);
    SDL_DestroySurface(s);
    return c;
}

static Bytes saveWith(SDL_Surface* s, bool (*save)(SDL_Surface*, SDL_IOStream*, bool))
{
    Bytes out;
    if (!s)
        return out;
    SDL_IOStream* io = SDL_IOFromDynamicMem();
    if (io && save(s, io, false)) {
        const Sint64 n = SDL_GetIOSize(io);
        out.resize(size_t(n));
        SDL_SeekIO(io, 0, SDL_IO_SEEK_SET);
        SDL_ReadIO(io, out.data(), out.size());
    }
    if (io)
        SDL_CloseIO(io);
    SDL_DestroySurface(s);
    return out;
}

bool decodePng(const Bytes& data, Image* out, std::string* error)
{
    return fromSurface(SDL_LoadPNG_IO(SDL_IOFromConstMem(data.data(), data.size()), true), out, "PNG", error);
}

Bytes encodePng(const Image& img)
{
    return saveWith(toSurface(img, SDL_PIXELFORMAT_RGBA32), SDL_SavePNG_IO);
}

bool decodeBmp(const Bytes& data, Image* out, std::string* error)
{
    return fromSurface(SDL_LoadBMP_IO(SDL_IOFromConstMem(data.data(), data.size()), true), out, "BMP", error);
}

Bytes encodeBmp(const Image& img)
{
    // Font atlases are ARGB8888 like tools/text_tool writes them.
    return saveWith(toSurface(img, SDL_PIXELFORMAT_ARGB8888), SDL_SaveBMP_IO);
}

// ------------------------------------------------- JPEG, PSD, GIF (stb)

bool decodeStb(const Bytes& data, Image* out, const char* what, std::string* error)
{
    int w = 0, h = 0, n = 0;
    stbi_uc* px = stbi_load_from_memory(data.data(), int(data.size()), &w, &h, &n, 4);
    if (!px) {
        if (error)
            *error = std::string(what) + ": " + (stbi_failure_reason() ? stbi_failure_reason() : "cannot decode");
        return false;
    }
    out->w = w;
    out->h = h;
    out->rgba.assign(px, px + size_t(w) * h * 4);
    stbi_image_free(px);
    return true;
}

// The merged picture of a PSD. stb_image takes white out of half transparent
// pixels, as Photoshop mixes it into the merged picture of a layered file
// with a transparent background. A plain alpha channel (any other file) has
// the colours as they are, so those are read a second time without it.
bool decodePsd(const Bytes& data, Image* out, std::string* error)
{
    if (!decodeStb(data, out, "PSD", error))
        return false;
    size_t at = 26;
    auto u16 = [&](size_t p) { return p + 2 <= data.size() ? uint32_t(data[p]) << 8 | data[p + 1] : 0u; };
    auto u32 = [&](size_t p) { return u16(p) << 16 | u16(p + 2); };
    const uint32_t channels = u16(12), h = u32(14);
    bool white = false;
    for (int section = 0; section < 3; ++section) {
        const uint32_t len = u32(at);
        if (section == 2 && len >= 6 && u32(at + 4) >= 2)
            white = (u16(at + 8) & 0x8000) != 0; // negative layer count: the alpha is the picture's transparency
        if (len > data.size() || (at += 4 + size_t(len)) > data.size())
            return true;
    }
    if (channels < 4 || white)
        return true;
    Bytes plain = data;
    plain[12] = 0;
    plain[13] = 3;
    if (u16(at) == 1) { // packed: the table of row lengths loses the other channels' rows
        const size_t table = at + 2 + size_t(h) * 2 * 3, more = size_t(h) * 2 * (channels - 3);
        if (table + more > plain.size())
            return true;
        plain.erase(plain.begin() + long(table), plain.begin() + long(table + more));
    }
    Image colours;
    if (decodeStb(plain, &colours, "PSD", nullptr) && colours.rgba.size() == out->rgba.size())
        for (size_t i = 0; i + 3 < out->rgba.size(); i += 4)
            for (size_t k = 0; k < 3; ++k)
                out->rgba[i + k] = colours.rgba[i + k];
    return true;
}

// ------------------------------------------------------------------ WebP

bool webpSupported()
{
    return MC2_MODKIT_WEBP + 0 != 0;
}

bool decodeWebp(const Bytes& data, Image* out, std::string* error)
{
#if MC2_MODKIT_WEBP
    int w = 0, h = 0;
    uint8_t* px = WebPDecodeRGBA(data.data(), data.size(), &w, &h);
    if (!px) {
        if (error)
            *error = "WebP: cannot decode";
        return false;
    }
    out->w = w;
    out->h = h;
    out->rgba.assign(px, px + size_t(w) * h * 4);
    WebPFree(px);
    return true;
#else
    (void)data;
    (void)out;
    if (error)
        *error = "WebP: this build has no WebP support; save the picture as PNG";
    return false;
#endif
}

// ------------------------------------------------------------------- DDS

namespace {

uint32_t le32(const Bytes& d, size_t o)
{
    return o + 4 <= d.size() ? uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 |
                                   uint32_t(d[o + 3]) << 24
                             : 0;
}

void rgb565(uint16_t c, uint8_t* out)
{
    const int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    out[0] = uint8_t((r << 3) | (r >> 2));
    out[1] = uint8_t((g << 2) | (g >> 4));
    out[2] = uint8_t((b << 3) | (b >> 2));
    out[3] = 255;
}

// one 4x4 colour block of BC1-BC3; `bc1` allows the 3-colour + transparent mode
void colourBlock(const uint8_t* b, bool bc1, uint8_t px[16][4])
{
    const uint16_t c0 = uint16_t(b[0] | b[1] << 8), c1 = uint16_t(b[2] | b[3] << 8);
    uint8_t pal[4][4];
    rgb565(c0, pal[0]);
    rgb565(c1, pal[1]);
    if (c0 > c1 || !bc1) {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = uint8_t((2 * pal[0][k] + pal[1][k]) / 3);
            pal[3][k] = uint8_t((pal[0][k] + 2 * pal[1][k]) / 3);
        }
        pal[2][3] = pal[3][3] = 255;
    } else {
        for (int k = 0; k < 3; ++k) {
            pal[2][k] = uint8_t((pal[0][k] + pal[1][k]) / 2);
            pal[3][k] = 0;
        }
        pal[2][3] = 255;
        pal[3][3] = 0;
    }
    const uint32_t bits = uint32_t(b[4]) | uint32_t(b[5]) << 8 | uint32_t(b[6]) << 16 | uint32_t(b[7]) << 24;
    for (int i = 0; i < 16; ++i)
        memcpy(px[i], pal[(bits >> (2 * i)) & 3], 4);
}

int maskShift(uint32_t m)
{
    if (!m)
        return -1;
    int s = 0;
    while (!(m & 1)) {
        m >>= 1;
        ++s;
    }
    return s;
}

uint8_t maskValue(uint32_t px, uint32_t m)
{
    const int s = maskShift(m);
    if (s < 0)
        return 255;
    const uint32_t max = m >> s;
    return uint8_t(((px & m) >> s) * 255 / (max ? max : 1));
}

} // namespace

bool decodeDds(const Bytes& d, Image* out, std::string* error)
{
    auto bad = [&](const char* why) {
        if (error)
            *error = std::string("DDS: ") + why;
        return false;
    };
    if (d.size() < 128 || le32(d, 0) != 0x20534444) // "DDS "
        return bad("not a DDS file");
    const uint32_t h = le32(d, 12), w = le32(d, 16);
    const uint32_t pf_flags = le32(d, 80), fourcc = le32(d, 84), bits = le32(d, 88);
    const uint32_t rm = le32(d, 92), gm = le32(d, 96), bm = le32(d, 100), am = le32(d, 104);
    if (!w || !h || w > 16384 || h > 16384)
        return bad("bad size");
    size_t off = 128;
    out->w = int(w);
    out->h = int(h);
    out->rgba.assign(size_t(w) * h * 4, 0);
    if (pf_flags & 0x4) { // FOURCC
        int kind = 0;
        if (fourcc == 0x31545844) // DXT1
            kind = 1;
        else if (fourcc == 0x32545844 || fourcc == 0x33545844) // DXT2/3
            kind = 2;
        else if (fourcc == 0x34545844 || fourcc == 0x35545844) // DXT4/5
            kind = 3;
        else
            return bad("only uncompressed and BC1-BC3 (DXT1/3/5) images are supported; save as PNG");
        const size_t block = kind == 1 ? 8 : 16;
        const uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
        if (off + size_t(bw) * bh * block > d.size())
            return bad("file is cut short");
        for (uint32_t by = 0; by < bh; ++by)
            for (uint32_t bx = 0; bx < bw; ++bx) {
                const uint8_t* b = &d[off + (size_t(by) * bw + bx) * block];
                uint8_t px[16][4];
                colourBlock(kind == 1 ? b : b + 8, kind == 1, px);
                if (kind == 2) {
                    for (int i = 0; i < 16; ++i) {
                        const int a = (b[i / 2] >> (4 * (i & 1))) & 15;
                        px[i][3] = uint8_t(a * 17);
                    }
                } else if (kind == 3) {
                    uint8_t a[8] = {b[0], b[1]};
                    if (a[0] > a[1]) {
                        for (int k = 1; k < 7; ++k)
                            a[k + 1] = uint8_t(((7 - k) * a[0] + k * a[1]) / 7);
                    } else {
                        for (int k = 1; k < 5; ++k)
                            a[k + 1] = uint8_t(((5 - k) * a[0] + k * a[1]) / 5);
                        a[6] = 0;
                        a[7] = 255;
                    }
                    uint64_t abits = 0;
                    for (int k = 0; k < 6; ++k)
                        abits |= uint64_t(b[2 + k]) << (8 * k);
                    for (int i = 0; i < 16; ++i)
                        px[i][3] = a[(abits >> (3 * i)) & 7];
                }
                for (int i = 0; i < 16; ++i) {
                    const uint32_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
                    if (x < w && y < h)
                        memcpy(&out->rgba[(size_t(y) * w + x) * 4], px[i], 4);
                }
            }
        return true;
    }
    if (!(pf_flags & 0x40) && !(pf_flags & 0x20000) && !(pf_flags & 0x2)) // RGB, LUMINANCE, ALPHA
        return bad("unsupported pixel format; save as PNG");
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32)
        return bad("unsupported bit depth");
    const size_t bpp = bits / 8;
    const size_t pitch = size_t(w) * bpp;
    if (off + pitch * h > d.size())
        return bad("file is cut short");
    const bool lum = (pf_flags & 0x20000) != 0;
    const bool has_alpha = (pf_flags & 0x1) || (pf_flags & 0x2);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const uint8_t* p = &d[off + y * pitch + x * bpp];
            uint32_t v = 0;
            for (size_t k = 0; k < bpp; ++k)
                v |= uint32_t(p[k]) << (8 * k);
            uint8_t* o = &out->rgba[(size_t(y) * w + x) * 4];
            if (lum) {
                o[0] = o[1] = o[2] = maskValue(v, rm ? rm : 0xFF);
            } else if (pf_flags & 0x40) {
                o[0] = maskValue(v, rm);
                o[1] = maskValue(v, gm);
                o[2] = maskValue(v, bm);
            } else {
                o[0] = o[1] = o[2] = 255;
            }
            o[3] = has_alpha ? maskValue(v, am) : 255;
        }
    return true;
}

// ------------------------------------------------------------- PSD write

Bytes encodePsd(const Image& img)
{
    Bytes o;
    auto u16 = [&](uint32_t v) {
        o.push_back(uint8_t(v >> 8));
        o.push_back(uint8_t(v));
    };
    auto u32 = [&](uint32_t v) {
        u16(v >> 16);
        u16(v & 0xFFFF);
    };
    const bool alpha = img.hasAlpha();
    const uint32_t channels = alpha ? 4 : 3;
    o.insert(o.end(), {'8', 'B', 'P', 'S'});
    u16(1);                     // version
    o.insert(o.end(), 6, 0);    // reserved
    u16(channels);
    u32(uint32_t(img.h));
    u32(uint32_t(img.w));
    u16(8);                     // depth
    u16(3);                     // RGB
    u32(0);                     // colour mode data
    u32(0);                     // image resources
    u32(0);                     // layer and mask info: no layers, the image is the merged data
    u16(0);                     // raw
    const size_t n = size_t(img.w) * img.h;
    for (uint32_t c = 0; c < channels; ++c)
        for (size_t i = 0; i < n; ++i)
            o.push_back(img.rgba[i * 4 + c]);
    return o;
}

std::vector<std::string> importImageExtensions()
{
    std::vector<std::string> e = {".png", ".tga", ".psd", ".jpg", ".jpeg", ".bmp", ".gif", ".dds"};
    if (webpSupported())
        e.push_back(".webp");
    return e;
}

std::vector<std::string> exportImageExtensions()
{
    return {".png", ".tga", ".psd", ".bmp"};
}

// --------------------------------------------------------------- generic

bool decodeImage(const std::string& path, const Bytes& data, Image* out, std::string* error)
{
    switch (imageFormatOf(path)) {
    case ImageFormat::Tga: return decodeTga(data, out, nullptr, error);
    case ImageFormat::Txm: return decodeTxm(data, out, error);
    case ImageFormat::Bmp: return decodeBmp(data, out, error);
    case ImageFormat::Png: return decodePng(data, out, error);
    case ImageFormat::Jpg: return decodeStb(data, out, "JPEG", error);
    case ImageFormat::Psd: return decodePsd(data, out, error);
    case ImageFormat::Gif: return decodeStb(data, out, "GIF", error);
    case ImageFormat::Webp: return decodeWebp(data, out, error);
    case ImageFormat::Dds: return decodeDds(data, out, error);
    default:
        if (error)
            *error = path + ": unsupported image type (use .png, .tga, .psd, .jpg, .bmp, .gif, .webp, .dds or .txm)";
        return false;
    }
}

bool decodeAnyImage(const std::string& path, const Bytes& d, Image* out, std::string* error)
{
    auto starts = [&](const char* magic, size_t n, size_t at = 0) {
        return d.size() >= at + n && !memcmp(d.data() + at, magic, n);
    };
    if (starts("\x89PNG", 4))
        return decodePng(d, out, error);
    if (starts("\xFF\xD8\xFF", 3))
        return decodeStb(d, out, "JPEG", error);
    if (starts("8BPS", 4))
        return decodePsd(d, out, error);
    if (starts("GIF8", 4))
        return decodeStb(d, out, "GIF", error);
    if (starts("RIFF", 4) && starts("WEBP", 4, 8))
        return decodeWebp(d, out, error);
    if (starts("BM", 2) && decodeBmp(d, out, nullptr))
        return true;
    if (starts("DDS ", 4))
        return decodeDds(d, out, error);
    return decodeImage(path, d, out, error);
}

bool encodeImage(const std::string& path, const Image& img, const Bytes* like, Bytes* out, std::string* error)
{
    switch (imageFormatOf(path)) {
    case ImageFormat::Tga: {
        TgaInfo info;
        Image ignore;
        if (like && !decodeTga(*like, &ignore, &info, nullptr))
            info.valid = false;
        *out = encodeTga(img, info.valid ? &info : nullptr);
        break;
    }
    case ImageFormat::Txm:
        if (img.w != img.h) {
            if (error)
                *error = "terrain tiles (.txm) must be square";
            return false;
        }
        *out = encodeTxm(img);
        break;
    case ImageFormat::Bmp: *out = encodeBmp(img); break;
    case ImageFormat::Png: *out = encodePng(img); break;
    case ImageFormat::Psd: *out = encodePsd(img); break;
    default:
        if (error)
            *error = path + ": unsupported image type";
        return false;
    }
    if (out->empty()) {
        if (error)
            *error = path + ": encoding failed";
        return false;
    }
    return true;
}

std::vector<std::string> checkReplacement(const std::string& game_path, const Image& original, const Image& repl,
                                          std::vector<std::string>* warnings)
{
    std::vector<std::string> problems;
    char buf[256];
    if (repl.empty()) {
        problems.push_back("the new image is empty");
        return problems;
    }
    if (!original.empty() && isPowerOfTwo(original.w) && isPowerOfTwo(original.h) &&
        (!isPowerOfTwo(repl.w) || !isPowerOfTwo(repl.h))) {
        snprintf(buf, sizeof(buf), "%dx%d: width and height must be powers of two (64, 128, 256...) like the original %dx%d",
                 repl.w, repl.h, original.w, original.h);
        problems.push_back(buf);
    }
    if (imageFormatOf(game_path) == ImageFormat::Txm) {
        if (repl.w != repl.h)
            problems.push_back("terrain tiles must be square");
        else if (!original.empty() && repl.w != original.w) {
            snprintf(buf, sizeof(buf), "terrain tiles must keep their size (%dx%d)", original.w, original.h);
            problems.push_back(buf);
        }
    }
    if (warnings && !original.empty() && (repl.w != original.w || repl.h != original.h)) {
        snprintf(buf, sizeof(buf), "size changes from %dx%d to %dx%d; UV coordinates are relative, so models and "
                 "terrain still line up, but interface art is drawn at its pixel size",
                 original.w, original.h, repl.w, repl.h);
        warnings->push_back(buf);
    }
    if (warnings && !original.empty() && original.hasAlpha() && !repl.hasAlpha())
        warnings->push_back("the original has transparency, the new image is fully opaque");
    return problems;
}

Image resized(const Image& img, int w, int h)
{
    Image out;
    if (img.empty() || w <= 0 || h <= 0)
        return out;
    if (w == img.w && h == img.h)
        return img;
    out.w = w;
    out.h = h;
    out.rgba.resize(size_t(w) * h * 4);
    // Each output pixel averages the source area it covers (shrinking) or
    // interpolates bilinearly (enlarging), in premultiplied alpha so
    // transparent pixels do not bleed their colour.
    const double sx = double(img.w) / w, sy = double(img.h) / h;
    auto src = [&](int x, int y, int c) {
        x = std::min(std::max(x, 0), img.w - 1);
        y = std::min(std::max(y, 0), img.h - 1);
        return double(img.rgba[(size_t(y) * img.w + x) * 4 + c]);
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            double acc[4] = {0, 0, 0, 0}, wsum = 0;
            if (sx > 1.0 || sy > 1.0) {
                const double x0 = x * sx, x1 = (x + 1) * sx, y0 = y * sy, y1 = (y + 1) * sy;
                for (int yy = int(y0); yy < int(std::ceil(y1)); ++yy)
                    for (int xx = int(x0); xx < int(std::ceil(x1)); ++xx) {
                        const double wx = std::min(x1, xx + 1.0) - std::max(x0, double(xx));
                        const double wy = std::min(y1, yy + 1.0) - std::max(y0, double(yy));
                        const double wgt = std::max(0.0, wx) * std::max(0.0, wy);
                        const double a = src(xx, yy, 3) / 255.0;
                        for (int c = 0; c < 3; ++c)
                            acc[c] += src(xx, yy, c) * a * wgt;
                        acc[3] += a * wgt;
                        wsum += wgt;
                    }
            } else {
                const double fx = (x + 0.5) * sx - 0.5, fy = (y + 0.5) * sy - 0.5;
                const int ix = int(std::floor(fx)), iy = int(std::floor(fy));
                const double tx = fx - ix, ty = fy - iy;
                for (int k = 0; k < 4; ++k) {
                    const int xx = ix + (k & 1), yy = iy + (k >> 1);
                    const double wgt = ((k & 1) ? tx : 1 - tx) * ((k >> 1) ? ty : 1 - ty);
                    const double a = src(xx, yy, 3) / 255.0;
                    for (int c = 0; c < 3; ++c)
                        acc[c] += src(xx, yy, c) * a * wgt;
                    acc[3] += a * wgt;
                    wsum += wgt;
                }
            }
            uint8_t* o = &out.rgba[(size_t(y) * w + x) * 4];
            const double a = wsum > 0 ? acc[3] / wsum : 0;
            for (int c = 0; c < 3; ++c)
                o[c] = uint8_t(std::lround(acc[3] > 0 ? std::min(255.0, acc[c] / acc[3]) : 0));
            o[3] = uint8_t(std::lround(std::min(1.0, a) * 255));
        }
    return out;
}

static int nearestPowerOfTwo(int v)
{
    int p = 1;
    while (p * 2 <= v)
        p *= 2;
    return (v - p <= p * 2 - v) ? p : p * 2;
}

Image fitTexture(const Image& img, const Image* original, std::vector<std::string>* notes, int max_size)
{
    if (img.empty())
        return img;
    int w = img.w, h = img.h;
    const bool want_pot = !original || original->empty() || (isPowerOfTwo(original->w) && isPowerOfTwo(original->h));
    if (want_pot && (!isPowerOfTwo(w) || !isPowerOfTwo(h))) {
        w = nearestPowerOfTwo(w);
        h = nearestPowerOfTwo(h);
    }
    while (max_size > 0 && (w > max_size || h > max_size)) {
        if (want_pot) {
            w = std::max(1, w / 2);
            h = std::max(1, h / 2);
        } else {
            const double f = double(max_size) / std::max(w, h);
            w = std::max(1, int(w * f));
            h = std::max(1, int(h * f));
        }
    }
    if (w == img.w && h == img.h)
        return img;
    if (notes) {
        char buf[200];
        snprintf(buf, sizeof(buf), "resized from %dx%d to %dx%d (%s)", img.w, img.h, w, h,
                 (img.w > max_size || img.h > max_size) && max_size > 0 ? "game textures are at most 1024 pixels"
                                                                       : "game textures need power-of-two sizes");
        notes->push_back(buf);
    }
    return resized(img, w, h);
}

Image scaled(const Image& img, int w, int h)
{
    Image out;
    if (img.empty() || w <= 0 || h <= 0)
        return out;
    out.w = w;
    out.h = h;
    out.rgba.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        const int sy = int(int64_t(y) * img.h / h);
        for (int x = 0; x < w; ++x) {
            const int sx = int(int64_t(x) * img.w / w);
            memcpy(&out.rgba[(size_t(y) * w + x) * 4], &img.rgba[(size_t(sy) * img.w + sx) * 4], 4);
        }
    }
    return out;
}

Image fitForGame(const std::string& out, const Image& img, const Image* original, std::vector<std::string>* notes)
{
    if (imageFormatOf(out) == ImageFormat::Txm) {
        const int side = original && !original->empty() ? original->w : 64;
        if (img.w == img.h && (img.w == side || (!original && isPowerOfTwo(img.w))))
            return img;
        notes->push_back("resized from " + std::to_string(img.w) + "x" + std::to_string(img.h) + " to " +
                         std::to_string(side) + "x" + std::to_string(side) + " (terrain tiles keep their size)");
        return resized(img, side, side);
    }
    if (imageFormatOf(out) == ImageFormat::Bmp)
        return img; // font atlases
    return fitTexture(img, original, notes);
}

} // namespace mc2mk
