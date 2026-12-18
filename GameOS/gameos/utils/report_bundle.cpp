// SPDX-License-Identifier: GPL-3.0-only
// See report_bundle.h.

#include "utils/report_bundle.h"

#include "gameos.hpp"
#include "gos_env.h"
#include "mc2_version.h"

#include <SDL3/SDL.h>
#include <zlib.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace report_bundle {

namespace {

bool readFile(const fs::path& p, std::string* out)
{
    std::ifstream f(p, std::ios::binary);
    if (!f)
        return false;
    std::ostringstream s;
    s << f.rdbuf();
    *out = s.str();
    return true;
}

// Regular files in dir that pass keep, newest first, at most max (0: all)
std::vector<fs::path> newestFiles(const fs::path& dir, bool (*keep)(const fs::path&), size_t max)
{
    std::vector<std::pair<fs::file_time_type, fs::path> > found;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2) || !keep(it->path()))
            continue;
        found.push_back(std::make_pair(it->last_write_time(e2), it->path()));
    }
    // newest first; equal times by name so the order is fixed
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : a.second.filename() > b.second.filename();
    });
    std::vector<fs::path> out;
    for (const auto& f : found)
        if (!max || out.size() < max)
            out.push_back(f.second);
    return out;
}

bool isLog(const fs::path& p)
{
    const std::string n = p.filename().string();
    return n.size() > 8 && n.compare(0, 4, "mc2-") == 0 && p.extension() == ".log";
}

bool isCfg(const fs::path& p)
{
    return p.extension() == ".cfg";
}

bool anyFile(const fs::path&)
{
    return true;
}

void le16(std::string& b, uint16_t v)
{
    b.push_back((char)(v & 0xff));
    b.push_back((char)(v >> 8));
}

void le32(std::string& b, uint32_t v)
{
    le16(b, (uint16_t)(v & 0xffff));
    le16(b, (uint16_t)(v >> 16));
}

std::string rawDeflate(const std::string& in)
{
    z_stream s = {};
    if (deflateInit2(&s, Z_BEST_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return std::string();
    std::string out(deflateBound(&s, (uLong)in.size()), '\0');
    s.next_in = (Bytef*)in.data();
    s.avail_in = (uInt)in.size();
    s.next_out = (Bytef*)&out[0];
    s.avail_out = (uInt)out.size();
    deflate(&s, Z_FINISH);
    out.resize(s.total_out);
    deflateEnd(&s);
    return out;
}

} // namespace

std::vector<Entry> collect(const std::string& user_dir, const std::string& system_info)
{
    std::vector<Entry> out;
    out.push_back(Entry("system.txt", system_info));
    const fs::path user(user_dir);
    std::string data;
    for (const fs::path& p : newestFiles(user / "logs", isLog, kNewestLogs))
        if (readFile(p, &data))
            out.push_back(Entry("logs/" + p.filename().string(), data));
    std::vector<fs::path> cfgs = newestFiles(user, isCfg, 0);
    std::sort(cfgs.begin(), cfgs.end());
    for (const fs::path& p : cfgs)
        if (readFile(p, &data))
            out.push_back(Entry("settings/" + p.filename().string(), data));
    for (const fs::path& p : newestFiles(user / "replays", anyFile, kNewestReplays))
        if (readFile(p, &data))
            out.push_back(Entry("replays/" + p.filename().string(), data));
    return out;
}

bool writeZip(const std::string& path, const std::vector<Entry>& entries, std::string* error)
{
    std::string out, central;
    // the time of the bundle, as a DOS date and time
    const time_t now = time(nullptr);
    struct tm t = {};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    const uint16_t dos_time = (uint16_t)((t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec / 2));
    const uint16_t dos_date = (uint16_t)(((t.tm_year - 80) << 9) | ((t.tm_mon + 1) << 5) | t.tm_mday);
    for (const Entry& e : entries) {
        const std::string packed = rawDeflate(e.second);
        const bool store = packed.empty() || packed.size() >= e.second.size();
        const std::string& body = store ? e.second : packed;
        const uint32_t crc = (uint32_t)crc32(0, (const Bytef*)e.second.data(), (uInt)e.second.size());
        const uint32_t offset = (uint32_t)out.size();
        for (std::string* b : {&out, &central}) {
            const bool cd = b == &central;
            le32(*b, cd ? 0x02014b50 : 0x04034b50);
            if (cd)
                le16(*b, 20);         // made by
            le16(*b, 20);             // needed
            le16(*b, 0x0800);         // UTF-8 names
            le16(*b, store ? 0 : 8);  // method
            le16(*b, dos_time);
            le16(*b, dos_date);
            le32(*b, crc);
            le32(*b, (uint32_t)body.size());
            le32(*b, (uint32_t)e.second.size());
            le16(*b, (uint16_t)e.first.size());
            le16(*b, 0); // extra
            if (cd) {
                le16(*b, 0); // comment
                le16(*b, 0); // disk
                le16(*b, 0); // internal attributes
                le32(*b, 0); // external attributes
                le32(*b, offset);
            }
            b->append(e.first);
        }
        out.append(body);
    }
    const uint32_t cd_offset = (uint32_t)out.size();
    out.append(central);
    le32(out, 0x06054b50);
    le16(out, 0);
    le16(out, 0);
    le16(out, (uint16_t)entries.size());
    le16(out, (uint16_t)entries.size());
    le32(out, (uint32_t)central.size());
    le32(out, cd_offset);
    le16(out, 0);
    std::ofstream f(fs::u8path(path), std::ios::binary);
    if (f)
        f.write(out.data(), (std::streamsize)out.size());
    if (!f) {
        if (error)
            *error = "cannot write " + path;
        return false;
    }
    return true;
}

std::string systemInfo()
{
    std::ostringstream s;
    s << "MechCommander 2 " << MC2_VERSION << "\n";
    s << "platform: " << SDL_GetPlatform() << "\n";
    const int v = SDL_GetVersion();
    s << "SDL: " << SDL_VERSIONNUM_MAJOR(v) << "." << SDL_VERSIONNUM_MINOR(v) << "." << SDL_VERSIONNUM_MICRO(v) << "\n";
    s << "processors: " << SDL_GetNumLogicalCPUCores() << "\n";
    s << "memory: " << SDL_GetSystemRAM() << " MB\n";
    const char* video = SDL_GetCurrentVideoDriver();
    s << "video driver: " << (video ? video : "(not started)") << "\n";
    s << "GPU drivers:";
    for (int i = 0; i < SDL_GetNumGPUDrivers(); i++)
        s << " " << SDL_GetGPUDriver(i);
    s << "\n";
    s << "language: " << (gos_Env(GosEnv::LANGUAGE) ? gos_Env(GosEnv::LANGUAGE) : "(saved choice)") << "\n";
    s << "(the logs hold the graphics card and the renderer the game used)\n";
    return s.str();
}

std::string outputDir(const std::string& user_dir)
{
    if (const char* dir = gos_Env(GosEnv::REPORT_DIR))
        return dir;
    if (const char* desktop = SDL_GetUserFolder(SDL_FOLDER_DESKTOP)) {
        std::error_code ec;
        if (fs::is_directory(fs::u8path(desktop), ec))
            return desktop;
    }
    return user_dir;
}

std::string newName()
{
    const time_t now = time(nullptr);
    struct tm t = {};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    char name[64];
    strftime(name, sizeof(name), "mc2-report-%Y%m%d-%H%M%S.zip", &t);
    return name;
}

std::string make(std::string* error)
{
    char user[1024];
    if (!gos_GetUserDataDirectory(user, sizeof(user))) {
        if (error)
            *error = "no user folder";
        return std::string();
    }
    const std::string dir = outputDir(user);
    std::error_code ec;
    fs::create_directories(fs::u8path(dir), ec);
    // two bundles in the same second must not overwrite each other
    std::string name = newName();
    const std::string stem = name.substr(0, name.size() - 4);
    for (int n = 2; fs::exists(fs::u8path(dir) / name, ec) && n < 100; n++)
        name = stem + "-" + std::to_string(n) + ".zip";
    std::string path = (fs::u8path(dir) / name).u8string();
    if (!writeZip(path, collect(user, systemInfo()), error))
        return std::string();
    return path;
}

} // namespace report_bundle
