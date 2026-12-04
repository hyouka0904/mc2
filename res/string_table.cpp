// SPDX-License-Identifier: GPL-3.0-only
#include "string_table.h"
#include "strings.res.cpp"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace mc2strings {

namespace {

struct Name {
    const char* name;
    unsigned id;
};

const Name kNames[] = {
#include "string_names.inc"
};

struct Table {
    std::vector<Record> byName;
    std::unordered_map<unsigned, size_t> byId;
    Table()
    {
        std::unordered_map<unsigned, const char*> texts;
        for (const StringResRecord& r : StringRecords)
            texts.emplace((unsigned)r.id_, r.str_);
        for (const Name& n : kNames) {
            auto t = texts.find(n.id);
            byName.push_back({n.name, n.id, t == texts.end() ? nullptr : t->second});
        }
        std::sort(byName.begin(), byName.end(),
                  [](const Record& a, const Record& b) { return std::strcmp(a.name, b.name) < 0; });
        for (size_t i = 0; i < byName.size(); ++i)
            byId.emplace(byName[i].id, i);
    }
};

const Table& table()
{
    static const Table t;
    return t;
}

} // namespace

const Record* records(size_t* count)
{
    *count = table().byName.size();
    return table().byName.data();
}

const Record* findName(const char* name)
{
    const std::vector<Record>& v = table().byName;
    auto it = std::lower_bound(v.begin(), v.end(), name,
                               [](const Record& r, const char* n) { return std::strcmp(r.name, n) < 0; });
    return it != v.end() && std::strcmp(it->name, name) == 0 ? &*it : nullptr;
}

const Record* findId(unsigned id)
{
    auto it = table().byId.find(id);
    return it == table().byId.end() ? nullptr : &table().byName[it->second];
}

} // namespace mc2strings
