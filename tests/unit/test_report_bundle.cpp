// SPDX-License-Identifier: GPL-3.0-only
// Tests for the bug report bundle (GameOS/gameos/utils/report_bundle.cpp).

#include "mc2test.h"

#include "utils/report_bundle.h"

#include <zlib.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace {
struct TempDir {
    fs::path path;
    explicit TempDir(const char* tag)
    {
        path = fs::temp_directory_path() / (std::string("mc2_report_") + tag);
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

// Writes a file and dates it age seconds back
void put(const fs::path& p, const std::string& text, int age)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::seconds(age));
}

uint32_t u16(const std::string& b, size_t at)
{
    return (uint8_t)b[at] | ((uint8_t)b[at + 1] << 8);
}

uint32_t u32(const std::string& b, size_t at)
{
    return u16(b, at) | (u16(b, at + 2) << 16);
}

// name -> contents, from the central directory (stored or deflated)
std::map<std::string, std::string> unzip(const std::string& z)
{
    std::map<std::string, std::string> out;
    const size_t eocd = z.size() - 22;
    if (z.size() < 22 || u32(z, eocd) != 0x06054b50)
        return out;
    const uint32_t count = u16(z, eocd + 10);
    size_t cd = u32(z, eocd + 16);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t method = u16(z, cd + 10), crc = u32(z, cd + 16);
        const uint32_t packed = u32(z, cd + 20), size = u32(z, cd + 24);
        const uint32_t nameLen = u16(z, cd + 28), offset = u32(z, cd + 42);
        const std::string name = z.substr(cd + 46, nameLen);
        cd += 46 + nameLen + u16(z, cd + 30) + u16(z, cd + 32);
        const size_t body = offset + 30 + u16(z, offset + 26) + u16(z, offset + 28);
        std::string data = z.substr(body, packed);
        if (method == 8) {
            std::string raw(size, '\0');
            z_stream s = {};
            inflateInit2(&s, -15);
            s.next_in = (Bytef*)data.data();
            s.avail_in = (uInt)data.size();
            s.next_out = (Bytef*)&raw[0];
            s.avail_out = (uInt)raw.size();
            inflate(&s, Z_FINISH);
            inflateEnd(&s);
            data = raw;
        }
        if ((uint32_t)crc32(0, (const Bytef*)data.data(), (uInt)data.size()) != crc)
            data = "<bad crc>";
        out[name] = data;
    }
    return out;
}
} // namespace

TEST(report_bundle_collects_the_newest_logs_settings_and_replays)
{
    TempDir t("collect");
    for (int i = 0; i < 5; i++)
        put(t.path / "logs" / ("mc2-2026120" + std::to_string(i) + "-000000-1.log"), "log " + std::to_string(i), 100 - i * 10);
    put(t.path / "logs" / "other.txt", "not a log", 0);
    put(t.path / "options.cfg", "[options]", 0);
    put(t.path / "mods.cfg", "[mods]", 0);
    put(t.path / "savegame" / "a.fit", "save", 0);
    put(t.path / "replays" / "old.mc2replay", "old", 50);
    put(t.path / "replays" / "new.mc2replay", "new", 5);

    const auto e = report_bundle::collect(t.path.string(), "system text");
    std::vector<std::string> names;
    for (const auto& x : e)
        names.push_back(x.first);
    const std::vector<std::string> want = {
        "system.txt",
        "logs/mc2-20261204-000000-1.log", "logs/mc2-20261203-000000-1.log", "logs/mc2-20261202-000000-1.log",
        "settings/mods.cfg", "settings/options.cfg",
        "replays/new.mc2replay", "replays/old.mc2replay"};
    CHECK(names == want);
    CHECK_EQ(e[0].second, std::string("system text"));
    CHECK_EQ(e[1].second, std::string("log 4"));
}

TEST(report_bundle_zip_round_trip)
{
    TempDir t("zip");
    std::string big;
    for (int i = 0; i < 2000; i++)
        big += "line " + std::to_string(i % 7) + "\n";
    const std::vector<report_bundle::Entry> e = {
        {"system.txt", "MechCommander 2"}, {"logs/mc2-1.log", big}, {"empty.cfg", ""}};
    const std::string path = (t.path / "r.zip").string();
    std::string error;
    CHECK(report_bundle::writeZip(path, e, &error));
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    const std::string z = s.str();
    CHECK(z.size() < big.size());  // the log was deflated
    const auto files = unzip(z);
    CHECK_EQ(files.size(), (size_t)3);
    CHECK_EQ(files.at("system.txt"), std::string("MechCommander 2"));
    CHECK(files.at("logs/mc2-1.log") == big);
    CHECK_EQ(files.at("empty.cfg"), std::string(""));
}

TEST(report_bundle_name)
{
    const std::string n = report_bundle::newName();
    CHECK_EQ(n.size(), std::string("mc2-report-20261218-120000.zip").size());
    CHECK_EQ(n.compare(0, 11, "mc2-report-"), 0);
}
