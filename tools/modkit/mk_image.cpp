// SPDX-License-Identifier: GPL-3.0-only
#include "mk_image.h"

#include <SDL3/SDL.h>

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

// --------------------------------------------------------------- generic

bool decodeImage(const std::string& path, const Bytes& data, Image* out, std::string* error)
{
    switch (imageFormatOf(path)) {
    case ImageFormat::Tga: return decodeTga(data, out, nullptr, error);
    case ImageFormat::Txm: return decodeTxm(data, out, error);
    case ImageFormat::Bmp: return decodeBmp(data, out, error);
    case ImageFormat::Png: return decodePng(data, out, error);
    default:
        if (error)
            *error = path + ": unsupported image type (use .tga, .txm, .bmp or .png)";
        return false;
    }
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

} // namespace mc2mk
