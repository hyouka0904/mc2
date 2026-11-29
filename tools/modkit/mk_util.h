// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_UTIL_H
#define MC2_MK_UTIL_H

// Small helpers shared by the mod kit (tools/modkit): file I/O, strings and
// zlib. Errors are reported as text so the command line tool and the studio
// can show them as they are.

#include <stdint.h>
#include <string>
#include <vector>

namespace mc2mk {

typedef std::vector<uint8_t> Bytes;

bool readFile(const std::string& path, Bytes* out, std::string* error = nullptr);
bool readText(const std::string& path, std::string* out, std::string* error = nullptr);
// Creates missing parent directories.
bool writeFile(const std::string& path, const void* data, size_t size, std::string* error = nullptr);
inline bool writeFile(const std::string& path, const Bytes& data, std::string* error = nullptr)
{
    return writeFile(path, data.data(), data.size(), error);
}
bool writeText(const std::string& path, const std::string& text, std::string* error = nullptr);

std::string lower(std::string s);
bool endsWith(const std::string& s, const std::string& suffix); // case-insensitive
std::string extension(const std::string& path);                // ".tga", lowercase
std::string baseName(const std::string& path);                 // "a/b.tga" -> "b.tga"
std::string stem(const std::string& path);                     // "a/b.tga" -> "b"
std::string dirName(const std::string& path);                  // "a/b.tga" -> "a"
std::string joinPath(const std::string& a, const std::string& b);
std::string replaceExtension(const std::string& path, const std::string& ext);
std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char sep);

// zlib streams (the 78 9c format the game uses everywhere).
bool inflateZlib(const uint8_t* data, size_t size, Bytes* out, size_t expected = 0);
Bytes deflateZlib(const uint8_t* data, size_t size, int level = 9);

// Little-endian readers and writers over a byte vector.
struct Reader {
    const uint8_t* p;
    size_t size, pos = 0;
    bool ok = true;
    Reader(const uint8_t* d, size_t n) : p(d), size(n) {}
    explicit Reader(const Bytes& b) : p(b.data()), size(b.size()) {}
    bool read(void* out, size_t n);
    uint32_t u32();
    float f32();
    uint8_t u8();
    size_t left() const { return pos <= size ? size - pos : 0; }
};

struct Writer {
    Bytes data;
    void put(const void* src, size_t n);
    void u32(uint32_t v) { put(&v, 4); }
    void f32(float v) { put(&v, 4); }
    void u8(uint8_t v) { data.push_back(v); }
};

} // namespace mc2mk

#endif
