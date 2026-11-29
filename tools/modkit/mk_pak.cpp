// SPDX-License-Identifier: GPL-3.0-only
#include "mk_pak.h"

#include <cstdio>
#include <cstring>
#include <sstream>

namespace mc2mk {

static const uint32_t kPakVersion = 0xFEEDFACE;
static const uint32_t kTypeShift = 29;
static const uint32_t kOffsetMask = (1u << kTypeShift) - 1;
enum { kRaw = 0, kFwf = 1, kLzd = 2, kHuff = 3, kZlib = 4, kNul = 7 };

bool readPak(const Bytes& file, std::vector<PakPacket>* out, std::string* error)
{
    auto fail = [&](const std::string& why) {
        if (error)
            *error = "PAK: " + why;
        return false;
    };
    Reader r(file);
    if (file.size() < 8 || r.u32() != kPakVersion)
        return fail("not a packet file");
    const uint32_t first = r.u32();
    if (first < 8 || first % 4 || first > file.size())
        return fail("bad packet table");
    const size_t n = first / 4 - 2;
    std::vector<uint32_t> table(n);
    for (size_t i = 0; i < n; ++i)
        table[i] = r.u32();
    out->clear();
    for (size_t i = 0; i < n; ++i) {
        PakPacket p;
        p.type = table[i] >> kTypeShift;
        const size_t off = table[i] & kOffsetMask;
        const size_t end = i + 1 < n ? (table[i + 1] & kOffsetMask) : file.size();
        if (off > end || end > file.size())
            return fail("packet " + std::to_string(i) + " is out of range");
        const uint8_t* d = file.data() + off;
        const size_t size = end - off;
        if (p.type == kLzd || p.type == kZlib) {
            if (size < 4)
                return fail("packet " + std::to_string(i) + " is truncated");
            const uint32_t unpacked = Reader(d, 4).u32();
            if (!inflateZlib(d + 4, size - 4, &p.data, unpacked))
                return fail("packet " + std::to_string(i) + " is damaged");
        } else if (p.type == kHuff) {
            return fail("Huffman packets are not supported");
        } else if (p.type != kNul) {
            p.data.assign(d, d + size);
        }
        out->push_back(std::move(p));
    }
    return true;
}

Bytes writePak(const std::vector<PakPacket>& packets)
{
    std::vector<Bytes> stored;
    for (const PakPacket& p : packets) {
        Writer w;
        if (p.type == kLzd || p.type == kZlib) {
            w.u32((uint32_t)p.data.size());
            const Bytes z = deflateZlib(p.data.data(), p.data.size());
            w.put(z.data(), z.size());
        } else if (p.type != kNul) {
            w.put(p.data.data(), p.data.size());
        }
        stored.push_back(std::move(w.data));
    }
    Writer out;
    const uint32_t first = uint32_t((packets.size() + 2) * 4);
    out.u32(kPakVersion);
    out.u32(first);
    uint32_t off = first;
    for (size_t i = 0; i < packets.size(); ++i) {
        out.u32(off | (packets[i].type << kTypeShift));
        off += (uint32_t)stored[i].size();
    }
    for (const Bytes& s : stored)
        out.put(s.data(), s.size());
    return out.data;
}

bool unpackPak(const std::string& pak_path, const std::string& dir, std::string* error)
{
    Bytes file;
    std::vector<PakPacket> packets;
    if (!readFile(pak_path, &file, error) || !readPak(file, &packets, error))
        return false;
    std::ostringstream list;
    list << "; packets of " << baseName(pak_path) << ": <number> <storage type> <file>\n";
    for (size_t i = 0; i < packets.size(); ++i) {
        const PakPacket& p = packets[i];
        std::string name = "-";
        if (p.type != kNul) {
            const bool wav = p.data.size() >= 12 && !memcmp(p.data.data(), "RIFF", 4) &&
                             !memcmp(p.data.data() + 8, "WAVE", 4);
            name = "packet_" + std::to_string(i) + (wav ? ".wav" : ".bin");
            if (!writeFile(joinPath(dir, name), p.data, error))
                return false;
        }
        list << i << " " << p.type << " " << name << "\n";
    }
    return writeText(joinPath(dir, "pak.txt"), list.str(), error);
}

bool packPak(const std::string& dir, const std::string& pak_path, std::string* error)
{
    std::string text;
    if (!readText(joinPath(dir, "pak.txt"), &text, error))
        return false;
    std::vector<PakPacket> packets;
    for (const std::string& raw : split(text, '\n')) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == ';')
            continue;
        std::istringstream in(line);
        size_t index;
        uint32_t type;
        std::string name;
        if (!(in >> index >> type >> name) || index != packets.size() || type > 7) {
            if (error)
                *error = "pak.txt: bad line \"" + line + "\" (packets must be numbered 0, 1, 2...)";
            return false;
        }
        PakPacket p;
        p.type = type;
        if (type != kNul && !readFile(joinPath(dir, name), &p.data, error))
            return false;
        packets.push_back(std::move(p));
    }
    return writeFile(pak_path, writePak(packets), error);
}

} // namespace mc2mk
