// SPDX-License-Identifier: GPL-3.0-only
#include "mk_util.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <zlib.h>

namespace fs = std::filesystem;

namespace mc2mk {

static fs::path u8path(const std::string& p)
{
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(p.begin(), p.end()));
#else
    return fs::u8path(p);
#endif
}

static FILE* openFile(const std::string& path, const char* mode)
{
#ifdef _WIN32
    std::wstring wmode(mode, mode + strlen(mode));
    return _wfopen(u8path(path).c_str(), wmode.c_str());
#else
    return fopen(path.c_str(), mode);
#endif
}

bool readFile(const std::string& path, Bytes* out, std::string* error)
{
    FILE* f = openFile(path, "rb");
    if (!f) {
        if (error)
            *error = "cannot open " + path;
        return false;
    }
    out->clear();
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out->insert(out->end(), buf, buf + n);
    const bool ok = !ferror(f);
    fclose(f);
    if (!ok && error)
        *error = "cannot read " + path;
    return ok;
}

bool readText(const std::string& path, std::string* out, std::string* error)
{
    Bytes b;
    if (!readFile(path, &b, error))
        return false;
    out->assign(b.begin(), b.end());
    return true;
}

bool writeFile(const std::string& path, const void* data, size_t size, std::string* error)
{
    std::error_code ec;
    const fs::path parent = u8path(path).parent_path();
    if (!parent.empty())
        fs::create_directories(parent, ec);
    FILE* f = openFile(path, "wb");
    if (!f) {
        if (error)
            *error = "cannot create " + path;
        return false;
    }
    const bool ok = (size == 0 || fwrite(data, 1, size, f) == size);
    const bool closed = fclose(f) == 0;
    if ((!ok || !closed) && error)
        *error = "cannot write " + path;
    return ok && closed;
}

bool writeText(const std::string& path, const std::string& text, std::string* error)
{
    return writeFile(path, text.data(), text.size(), error);
}

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}

bool endsWith(const std::string& s, const std::string& suffix)
{
    return s.size() >= suffix.size() && lower(s.substr(s.size() - suffix.size())) == lower(suffix);
}

std::string baseName(const std::string& path)
{
    const size_t i = path.find_last_of("/\\");
    return i == std::string::npos ? path : path.substr(i + 1);
}

std::string dirName(const std::string& path)
{
    const size_t i = path.find_last_of("/\\");
    return i == std::string::npos ? std::string() : path.substr(0, i);
}

std::string extension(const std::string& path)
{
    const std::string b = baseName(path);
    const size_t i = b.rfind('.');
    return i == std::string::npos ? std::string() : lower(b.substr(i));
}

std::string stem(const std::string& path)
{
    const std::string b = baseName(path);
    const size_t i = b.rfind('.');
    return i == std::string::npos ? b : b.substr(0, i);
}

std::string joinPath(const std::string& a, const std::string& b)
{
    if (a.empty())
        return b;
    if (b.empty())
        return a;
    const char last = a.back();
    return (last == '/' || last == '\\') ? a + b : a + "/" + b;
}

std::string replaceExtension(const std::string& path, const std::string& ext)
{
    const std::string d = dirName(path);
    const std::string s = stem(path) + ext;
    return d.empty() ? s : d + "/" + s;
}

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ')
        ++a;
    while (b > a && (unsigned char)s[b - 1] <= ' ')
        --b;
    return s.substr(a, b - a);
}

std::vector<std::string> split(const std::string& s, char sep)
{
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        const size_t i = s.find(sep, start);
        out.push_back(s.substr(start, i - start));
        if (i == std::string::npos)
            break;
        start = i + 1;
    }
    return out;
}

bool inflateZlib(const uint8_t* data, size_t size, Bytes* out, size_t expected)
{
    z_stream s;
    memset(&s, 0, sizeof(s));
    if (inflateInit(&s) != Z_OK)
        return false;
    out->clear();
    out->reserve(expected ? expected : size * 4);
    s.next_in = const_cast<Bytef*>(data);
    s.avail_in = (uInt)size;
    uint8_t buf[65536];
    int r;
    do {
        s.next_out = buf;
        s.avail_out = sizeof(buf);
        r = inflate(&s, Z_NO_FLUSH);
        if (r != Z_OK && r != Z_STREAM_END) {
            inflateEnd(&s);
            return false;
        }
        out->insert(out->end(), buf, buf + (sizeof(buf) - s.avail_out));
    } while (r != Z_STREAM_END && (s.avail_in > 0 || s.avail_out == 0));
    inflateEnd(&s);
    return r == Z_STREAM_END && (!expected || out->size() == expected);
}

Bytes deflateZlib(const uint8_t* data, size_t size, int level)
{
    uLongf n = compressBound((uLong)size);
    Bytes out(n);
    if (compress2(out.data(), &n, data, (uLong)size, level) != Z_OK)
        return Bytes();
    out.resize(n);
    return out;
}

bool Reader::read(void* out, size_t n)
{
    if (!ok || pos + n > size) {
        ok = false;
        memset(out, 0, n);
        return false;
    }
    memcpy(out, p + pos, n);
    pos += n;
    return true;
}

uint32_t Reader::u32()
{
    uint8_t b[4];
    read(b, 4);
    return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
}

float Reader::f32()
{
    const uint32_t v = u32();
    float f;
    memcpy(&f, &v, 4);
    return f;
}

uint8_t Reader::u8()
{
    uint8_t b = 0;
    read(&b, 1);
    return b;
}

void Writer::put(const void* src, size_t n)
{
    const uint8_t* s = static_cast<const uint8_t*>(src);
    data.insert(data.end(), s, s + n);
}

} // namespace mc2mk
