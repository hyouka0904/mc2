// SPDX-License-Identifier: GPL-3.0-only
// The game's built-in (English) string table by name, for the resource
// library and the mod tools (mc2strings). The names come from
// strings/strings.res.h (generated string_names.inc).
#ifndef MC2_STRING_TABLE_H
#define MC2_STRING_TABLE_H

#include <cstddef>

namespace mc2strings {

struct Record {
    const char* name; // "IDS_MM_EXIT"
    unsigned id;
    const char* english; // NULL: the name has no text
};

// Every name, sorted by name
const Record* records(size_t* count);
const Record* findName(const char* name);
const Record* findId(unsigned id);

} // namespace mc2strings

#endif
