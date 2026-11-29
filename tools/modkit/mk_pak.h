// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_PAK_H
#define MC2_MK_PAK_H

// Packet files (.pak): Betty's voice lines, mission data packs (F4).
//
// Layout (little endian): u32 0xFEEDFACE, u32 offset of the first packet,
// then one u32 per packet: offset | storage type << 29. A packet runs to the
// next packet's offset (the last to the end of the file). Types: 0 raw,
// 1 file-in-file, 2 LZ and 4 zlib (both: u32 unpacked size + zlib stream),
// 7 empty.

#include "mk_util.h"

namespace mc2mk {

struct PakPacket {
    uint32_t type = 0; // storage type as stored
    Bytes data;        // unpacked contents
};

bool readPak(const Bytes& file, std::vector<PakPacket>* out, std::string* error);
// Packets of type 2 or 4 are compressed again; others are stored as they are.
Bytes writePak(const std::vector<PakPacket>& packets);

// Unpacks into `dir`: packet_<n>.<ext> (ext guessed: .wav for RIFF data,
// .bin otherwise) plus pak.txt listing "<n> <type> <file>" so that pack()
// rebuilds the same packet list.
bool unpackPak(const std::string& pak_path, const std::string& dir, std::string* error);
bool packPak(const std::string& dir, const std::string& pak_path, std::string* error);

} // namespace mc2mk

#endif
