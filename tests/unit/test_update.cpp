// SPDX-License-Identifier: GPL-3.0-only
// Tests for the update check (GameOS/gameos/update/gos_update): version
// parsing and ordering, the GitHub release JSON, update.ini, and a full
// background check against a tiny HTTP server on 127.0.0.1.

#include "mc2test.h"

#include "update/gos_update.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <zlib.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define CLOSESOCK closesocket
#else
#include <signal.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
#define CLOSESOCK close
#endif

using namespace gos_update;

namespace {

Version ver(const char* s)
{
    Version v;
    CHECK(parseVersion(s, &v));
    return v;
}

int cmp(const char* a, const char* b) { return compareVersions(ver(a), ver(b)); }

const char* kReleaseJson =
    "{\n"
    "  \"url\": \"https://api.github.com/repos/hyouka0904/mc2/releases/1\",\n"
    "  \"html_url\": \"https://github.com/hyouka0904/mc2/releases/tag/v1.4.0\",\n"
    "  \"tag_name\": \"v1.4.0\",\n"
    "  \"name\": \"MechCommander 2 1.4.0 \\u4e2d\\u6587 \\\"q\\\"\",\n"
    "  \"draft\": false,\n"
    "  \"prerelease\": false,\n"
    "  \"author\": {\"login\": \"x\", \"id\": 1, \"site_admin\": false},\n"
    "  \"assets\": [{\"name\": \"a.zip\", \"size\": 123, \"tag_name\": \"v9.9.9\"}, null, 1.5e3],\n"
    "  \"body\": \"line1\\nline2\"\n"
    "}\n";

// Answers each connection with `status` and `body`, then closes it.
struct TinyServer {
    sock_t listener = (sock_t)-1;
    int port = 0;
    std::atomic<int> requests{0};
    std::string status = "200 OK";
    std::string body;
    std::map<std::string, std::string> routes; // path -> body (else `body`)
    std::atomic<int> dropAfter{-1};  // >= 0: the next answer stops after that many body bytes
    bool ranges = true;               // answer "Range: bytes=N-" with 206
    std::atomic<bool> hold{false};    // a dropped answer keeps its socket open (a stall)
    sock_t held = (sock_t)-1;
    std::vector<std::string> rangeLog; // the Range header of each request ("" if none)
    std::thread thread;
    std::atomic<bool> stop{false};

    bool start()
    {
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
#ifndef _WIN32
        // A client that stops early (the cancel test) closes the socket
        // while send() still runs; without this macOS kills the test.
        signal(SIGPIPE, SIG_IGN);
#endif
        listener = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(listener, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(listener, 4) != 0)
            return false;
        socklen_t len = sizeof(addr);
        getsockname(listener, (sockaddr*)&addr, &len);
        port = ntohs(addr.sin_port);
        thread = std::thread([this] {
            while (!stop) {
                sock_t c = accept(listener, nullptr, nullptr);
                if (c == (sock_t)-1 || stop) {
                    if (c != (sock_t)-1)
                        CLOSESOCK(c);
                    break;
                }
                std::string req;
                char buf[1024];
                while (req.find("\r\n\r\n") == std::string::npos) {
                    const int n = (int)recv(c, buf, sizeof(buf), 0);
                    if (n <= 0)
                        break;
                    req.append(buf, n);
                }
                ++requests;
                std::string path;
                const size_t sp = req.find(' ');
                if (sp != std::string::npos)
                    path = req.substr(sp + 1, req.find(' ', sp + 1) - sp - 1);
                std::string st = status;
                std::string b = body;
                if (!routes.empty()) {
                    auto it = routes.find(path);
                    if (it != routes.end())
                        b = it->second;
                    else {
                        st = "404 Not Found";
                        b = "missing";
                    }
                }
                std::string range;
                const size_t rp = req.find("\r\nRange: bytes=");
                if (rp != std::string::npos)
                    range = req.substr(rp + 15, req.find("\r\n", rp + 2) - rp - 15);
                rangeLog.push_back(range);
                std::string extra;
                if (!range.empty() && ranges && st == "200 OK") {
                    char* dash = nullptr;
                    const size_t from = (size_t)strtoull(range.c_str(), &dash, 10);
                    size_t to = b.size() - 1;
                    if (dash && *dash == '-' && dash[1])
                        to = (std::min)(to, (size_t)strtoull(dash + 1, nullptr, 10));
                    if (from >= b.size() || to < from) {
                        st = "416 Range Not Satisfiable";
                        b.clear();
                    } else {
                        extra = "Content-Range: bytes " + std::to_string(from) + "-" + std::to_string(to) + "/" +
                                std::to_string(b.size()) + "\r\n";
                        b = b.substr(from, to - from + 1);
                        st = "206 Partial Content";
                    }
                }
                const std::string head = "HTTP/1.1 " + st + "\r\nContent-Type: application/json\r\n" + extra +
                                         "Content-Length: " + std::to_string(b.size()) +
                                         "\r\nConnection: close\r\n\r\n";
                const int drop = dropAfter.exchange(-1);
                const std::string resp = head + (drop >= 0 && (size_t)drop < b.size() ? b.substr(0, drop) : b);
                send(c, resp.data(), (int)resp.size(), 0);
                if (held != (sock_t)-1) {
                    CLOSESOCK(held);
                    held = (sock_t)-1;
                }
                if (drop >= 0 && hold.exchange(false))
                    held = c; // closed at the next request: the client must give up first
                else
                    CLOSESOCK(c);
            }
        });
        return true;
    }

    std::string url(const char* path = "/latest") const
    {
        return "http://127.0.0.1:" + std::to_string(port) + path;
    }

    ~TinyServer()
    {
        stop = true;
        // Wake accept() with one last connection.
        sock_t s = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons((unsigned short)port);
        connect(s, (sockaddr*)&addr, sizeof(addr));
        CLOSESOCK(s);
        if (thread.joinable())
            thread.join();
        if (held != (sock_t)-1)
            CLOSESOCK(held);
        CLOSESOCK(listener);
    }
};

std::string statePath(const char* name)
{
    const std::string p = std::string("unit_update_") + name + ".ini";
    remove(p.c_str());
    return p;
}

} // namespace

TEST(update_parse_version)
{
    Version v = ver("v1.2.3");
    CHECK_EQ(v.major, 1);
    CHECK_EQ(v.minor, 2);
    CHECK_EQ(v.patch, 3);
    CHECK(v.pre.empty());
    v = ver("1.2");
    CHECK_EQ(v.patch, 0);
    v = ver("2.0.0-beta.1+build.5");
    CHECK_EQ(v.pre, std::string("beta.1"));
    CHECK(!parseVersion("", nullptr));
    CHECK(!parseVersion("1", nullptr));
    CHECK(!parseVersion("1.x", nullptr));
    CHECK(!parseVersion("1.2.3-", nullptr));
    CHECK(!parseVersion("1.2.3 ", nullptr));
    CHECK(!parseVersion("release", nullptr));
}

TEST(update_compare_versions)
{
    CHECK(cmp("1.0.0", "1.0.0") == 0);
    CHECK(cmp("1.0", "1.0.0") == 0);
    CHECK(cmp("1.0.1", "1.0.0") > 0);
    CHECK(cmp("1.10.0", "1.9.9") > 0);
    CHECK(cmp("2.0.0", "1.99.99") > 0);
    CHECK(cmp("1.0.0-beta", "1.0.0") < 0);
    CHECK(cmp("1.0.0-alpha", "1.0.0-alpha.1") < 0);
    CHECK(cmp("1.0.0-alpha.1", "1.0.0-alpha.beta") < 0);
    CHECK(cmp("1.0.0-beta.2", "1.0.0-beta.11") < 0);
    CHECK(cmp("1.0.0-rc.1", "1.0.0-beta.11") > 0);
}

TEST(update_development_builds)
{
    CHECK(isDevelopmentBuild("0.0.0-dev"));
    CHECK(isDevelopmentBuild("0.0.0-test"));
    CHECK(isDevelopmentBuild("1.2.0-14-gabc1234"));
    CHECK(isDevelopmentBuild("1.2.0-14-gabc1234-dirty"));
    CHECK(isDevelopmentBuild("1.2.0-rc.1-3-g0123abcd"));
    CHECK(isDevelopmentBuild("1.2.0-dirty"));
    CHECK(isDevelopmentBuild("abc1234"));
    CHECK(!isDevelopmentBuild("1.2.0"));
    CHECK(!isDevelopmentBuild("0.3.1"));
    CHECK(!isDevelopmentBuild("1.2.0-beta.1"));
}

TEST(update_format_size)
{
    CHECK(formatSize(0) == "0 KB");
    CHECK(formatSize(1) == "1 KB");
    CHECK(formatSize(850 * 1024) == "850 KB");
    CHECK(formatSize(12 * 1024 * 1024 + 300 * 1024) == "12.3 MB");
    CHECK(formatSize((int64_t)999 * 1024 * 1024) == "999.0 MB");
    CHECK(formatSize((int64_t)1280 * 1024 * 1024) == "1.25 GB");
    CHECK(formatSize(-5) == "0 KB");
    CHECK(formatProgress((int64_t)3 * 1024 * 1024, (int64_t)120 * 1024 * 1024) == "3.0 / 120.0 MB");
    CHECK(formatProgress(200 * 1024, 500 * 1024) == "200 / 500 KB");
    CHECK(formatProgress((int64_t)900 * 1024 * 1024, (int64_t)2048 * 1024 * 1024) == "0.88 / 2.00 GB");
    CHECK(formatProgress(10, 5) == "0 / 0 KB");
}

TEST(update_parse_release_json)
{
    Release r;
    CHECK(parseLatestRelease(kReleaseJson, &r));
    CHECK_EQ(r.version, std::string("1.4.0"));
    CHECK_EQ(r.url, std::string("https://github.com/hyouka0904/mc2/releases/tag/v1.4.0"));

    CHECK(!parseLatestRelease("", &r));
    CHECK(!parseLatestRelease("[]", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"v1.0.0\"", &r));
    CHECK(!parseLatestRelease("{\"message\": \"Not Found\"}", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"nightly\"}", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"v2.0.0\", \"draft\": true}", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"v2.0.0\", \"prerelease\": true}", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"v2.0.0\" \"x\": 1}", &r));
    CHECK(!parseLatestRelease("{\"tag_name\": \"v2.0.0\", \"x\": \"\\q\"}", &r));

    // A page outside github.com is never opened.
    CHECK(parseLatestRelease("{\"tag_name\": \"2.0.0\", \"html_url\": \"https://evil.example/x\"}", &r));
    CHECK_EQ(r.version, std::string("2.0.0"));
    CHECK_EQ(r.url, std::string(kReleasesPage));
}

TEST(update_state_file)
{
    const std::string path = statePath("state");
    State s;
    CHECK(!loadState(path, &s));
    CHECK(s.checkEnabled);
    s.checkEnabled = false;
    s.lastCheck = 1700000000;
    s.latestVersion = "1.4.0";
    s.latestUrl = "https://github.com/hyouka0904/mc2/releases/tag/v1.4.0";
    CHECK(saveState(path, s));
    State t;
    CHECK(loadState(path, &t));
    CHECK(!t.checkEnabled);
    CHECK_EQ(t.lastCheck, (int64_t)1700000000);
    CHECK_EQ(t.latestVersion, s.latestVersion);
    CHECK_EQ(t.latestUrl, s.latestUrl);
    remove(path.c_str());
}

TEST(update_should_notify)
{
    State s;
    s.latestVersion = "1.4.0";
    CHECK(shouldNotify(s, "1.3.2"));
    CHECK(!shouldNotify(s, "1.4.0"));
    CHECK(!shouldNotify(s, "1.5.0"));
    CHECK(shouldNotify(s, "9b62e18-dirty")); // development build
    s.latestVersion = "";
    CHECK(!shouldNotify(s, "1.3.2"));
}

TEST(update_check_against_local_server)
{
    // CI sets MC2_NO_UPDATE_CHECK=1 for the game; this test needs the check.
#ifdef _WIN32
    _putenv("MC2_NO_UPDATE_CHECK=");
    _putenv("MC2_UPDATE_URL=");
#else
    unsetenv("MC2_NO_UPDATE_CHECK");
    unsetenv("MC2_UPDATE_URL");
#endif
    TinyServer server;
    CHECK(server.start());
    server.body = kReleaseJson;
    const std::string path = statePath("check");

    // Newer release: Available, and the answer is cached.
    Config cfg;
    cfg.currentVersion = "1.3.0";
    cfg.url = server.url();
    cfg.statePath = path;
    cfg.now = 1700000000;
    resetForTests();
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::Available);
    CHECK_EQ(available().version, std::string("1.4.0"));
    CHECK_EQ(server.requests.load(), 1);
    State s;
    CHECK(loadState(path, &s));
    CHECK_EQ(s.latestVersion, std::string("1.4.0"));
    CHECK_EQ(s.lastCheck, (int64_t)1700000000);

    // Within a day: no request, same answer from update.ini.
    resetForTests();
    cfg.now += 3600;
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::Available);
    CHECK_EQ(server.requests.load(), 1);

    // Asking again at once works from the cached state too
    checkNow();
    waitForCheck();
    CHECK(status() == Status::Available);
    CHECK_EQ(server.requests.load(), 2);

    // A day later the server is asked again; already up to date.
    resetForTests();
    cfg.now += kCheckInterval;
    cfg.currentVersion = "1.4.0";
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::UpToDate);
    CHECK_EQ(server.requests.load(), 3);

    // Server errors leave the cached answer alone.
    server.status = "500 Internal Server Error";
    resetForTests();
    cfg.force = true;
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::CheckFailed);
    CHECK(loadState(path, &s));
    CHECK_EQ(s.latestVersion, std::string("1.4.0"));

    // check=0 in update.ini turns it off without asking.
    s.checkEnabled = false;
    CHECK(saveState(path, s));
    const int before = server.requests.load();
    resetForTests();
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::Disabled);
    CHECK_EQ(server.requests.load(), before);

    // Development builds never ask.
    remove(path.c_str());
    resetForTests();
    cfg.currentVersion = "1.3.0-5-gdeadbee";
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::Disabled);
    CHECK_EQ(server.requests.load(), before);
    remove(path.c_str());
    resetForTests();
}

//==============================================================================
// Test channel, packages, installing

namespace {

const char* kReleaseList =
    "[\n"
    "  {\"tag_name\": \"v1.5.0-test.7\", \"prerelease\": true, \"draft\": false,\n"
    "   \"html_url\": \"https://github.com/hyouka0904/mc2/releases/tag/v1.5.0-test.7\",\n"
    "   \"assets\": [\n"
    "     {\"name\": \"MechCommander2-1.5.0-test.7-windows-x64.zip\", \"size\": 10,\n"
    "      \"browser_download_url\": \"https://github.com/hyouka0904/mc2/releases/download/v1.5.0-test.7/MechCommander2-1.5.0-test.7-windows-x64.zip\"},\n"
    "     {\"name\": \"MechCommander2-1.5.0-test.7-linux-x86_64.tar.gz\", \"size\": 20,\n"
    "      \"browser_download_url\": \"https://github.com/hyouka0904/mc2/releases/download/v1.5.0-test.7/MechCommander2-1.5.0-test.7-linux-x86_64.tar.gz\"},\n"
    "     {\"name\": \"../evil\", \"size\": 1, \"browser_download_url\": \"https://x/y\"},\n"
    "     {\"name\": \"SHA256SUMS.txt\", \"size\": 300,\n"
    "      \"browser_download_url\": \"https://github.com/hyouka0904/mc2/releases/download/v1.5.0-test.7/SHA256SUMS.txt\"}]},\n"
    "  {\"tag_name\": \"v9.0.0\", \"draft\": true},\n"
    "  {\"tag_name\": \"v1.4.0\", \"prerelease\": false,\n"
    "   \"html_url\": \"https://github.com/hyouka0904/mc2/releases/tag/v1.4.0\", \"assets\": []},\n"
    "  {\"tag_name\": \"v1.5.0-test.6\", \"prerelease\": true},\n"
    "  {\"tag_name\": \"nightly\", \"prerelease\": true}\n"
    "]\n";

std::string readFile(const std::string& path)
{
    std::ifstream in(path.c_str(), std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void writeFile(const std::string& path, const std::string& data)
{
    std::ofstream o(path.c_str(), std::ios::binary | std::ios::trunc);
    o << data;
}

bool exists(const std::string& path)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (f)
        fclose(f);
    return f != nullptr;
}

void makeDir(const std::string& p)
{
#ifdef _WIN32
    CreateDirectoryA(p.c_str(), nullptr);
#else
    mkdir(p.c_str(), 0755);
#endif
}

// --- a tiny zip writer: entry 0 stored, others deflated
void putLe16(std::string& s, unsigned v) { s += (char)(v & 255); s += (char)(v >> 8); }
void putLe32(std::string& s, uint32_t v) { putLe16(s, v & 0xffff); putLe16(s, v >> 16); }

std::string makeZip(const std::vector<std::pair<std::string, std::string>>& files)
{
    std::string out, cd;
    int index = 0;
    for (const auto& f : files) {
        const bool deflated = index++ > 0;
        std::string data = f.second;
        if (deflated) {
            z_stream z;
            memset(&z, 0, sizeof(z));
            deflateInit2(&z, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
            std::string packed(compressBound((uLong)data.size()) + 64, '\0');
            z.next_in = (Bytef*)data.data();
            z.avail_in = (uInt)data.size();
            z.next_out = (Bytef*)&packed[0];
            z.avail_out = (uInt)packed.size();
            deflate(&z, Z_FINISH);
            packed.resize(z.total_out);
            deflateEnd(&z);
            data = packed;
        }
        const uint32_t crc = (uint32_t)crc32(0, (const Bytef*)f.second.data(), (uInt)f.second.size());
        const uint32_t offset = (uint32_t)out.size();
        putLe32(out, 0x04034b50); putLe16(out, 20); putLe16(out, 0); putLe16(out, deflated ? 8 : 0);
        putLe32(out, 0); putLe32(out, crc); putLe32(out, (uint32_t)data.size());
        putLe32(out, (uint32_t)f.second.size()); putLe16(out, (unsigned)f.first.size()); putLe16(out, 0);
        out += f.first;
        out += data;
        putLe32(cd, 0x02014b50); putLe16(cd, 20); putLe16(cd, 20); putLe16(cd, 0); putLe16(cd, deflated ? 8 : 0);
        putLe32(cd, 0); putLe32(cd, crc); putLe32(cd, (uint32_t)data.size()); putLe32(cd, (uint32_t)f.second.size());
        putLe16(cd, (unsigned)f.first.size()); putLe16(cd, 0); putLe16(cd, 0); putLe16(cd, 0); putLe16(cd, 0);
        putLe32(cd, 0); putLe32(cd, offset);
        cd += f.first;
    }
    const uint32_t cdOffset = (uint32_t)out.size();
    out += cd;
    putLe32(out, 0x06054b50); putLe16(out, 0); putLe16(out, 0); putLe16(out, (unsigned)files.size());
    putLe16(out, (unsigned)files.size()); putLe32(out, (uint32_t)cd.size()); putLe32(out, cdOffset); putLe16(out, 0);
    return out;
}

// --- a tiny tar writer
struct TarEntry {
    std::string name;
    std::string data;
    char type = '0';
    std::string link;
    unsigned mode = 0644;
};

void tarHeader(std::string& out, const std::string& name, size_t size, char type, const std::string& link,
               unsigned mode)
{
    char h[512];
    memset(h, 0, sizeof(h));
    strncpy(h, name.c_str(), 99);
    snprintf(h + 100, 8, "%07o", mode);
    snprintf(h + 108, 8, "%07o", 0);
    snprintf(h + 116, 8, "%07o", 0);
    snprintf(h + 124, 12, "%011o", (unsigned)size);
    snprintf(h + 136, 12, "%011o", 0);
    h[156] = type;
    strncpy(h + 157, link.c_str(), 99);
    memcpy(h + 257, "ustar\0" "00", 8);
    memset(h + 148, ' ', 8);
    unsigned sum = 0;
    for (unsigned char c : h)
        sum += c;
    snprintf(h + 148, 8, "%06o", sum);
    out.append(h, 512);
}

void tarData(std::string& out, const std::string& data)
{
    out += data;
    out.append((512 - data.size() % 512) % 512, '\0');
}

std::string makeTar(const std::vector<TarEntry>& entries)
{
    std::string out;
    for (const TarEntry& e : entries) {
        if (e.name.size() > 99) {
            // pax header with the long path
            std::string rec = " path=" + e.name + "\n";
            std::string len = std::to_string(rec.size() + 2);
            std::string full = len + rec;
            if (full.size() != std::stoul(len))
                full = std::to_string(full.size()) + rec;
            tarHeader(out, "PaxHeader", full.size(), 'x', "", 0644);
            tarData(out, full);
        }
        tarHeader(out, e.name.substr(0, 99), e.data.size(), e.type, e.link, e.mode);
        tarData(out, e.data);
    }
    out.append(1024, '\0');
    return out;
}

void writeGz(const std::string& path, const std::string& data)
{
    gzFile g = gzopen(path.c_str(), "wb");
    gzwrite(g, data.data(), (unsigned)data.size());
    gzclose(g);
}

} // namespace

TEST(update_parse_release_list)
{
    Release r;
    // Stable channel: pre-releases and drafts are skipped
    CHECK(parseReleases(kReleaseList, false, &r));
    CHECK_EQ(r.version, std::string("1.4.0"));
    CHECK(!r.prerelease);
    // Test channel: the newest, pre-release or not
    CHECK(parseReleases(kReleaseList, true, &r));
    CHECK_EQ(r.version, std::string("1.5.0-test.7"));
    CHECK(r.prerelease);
    CHECK_EQ(r.assets.size(), (size_t)3); // "../evil" dropped
    CHECK_EQ(r.assets[1].name, std::string("MechCommander2-1.5.0-test.7-linux-x86_64.tar.gz"));
    CHECK_EQ(r.assets[1].size, (int64_t)20);
    // A single object works too (releases/latest)
    CHECK(parseReleases(kReleaseJson, true, &r));
    CHECK_EQ(r.version, std::string("1.4.0"));
    CHECK(!parseReleases("[]", true, &r));
    CHECK(!parseReleases("[{\"tag_name\": \"v2.0.0\", \"draft\": true}]", true, &r));
    // A release sorts after its own test versions
    CHECK(parseReleases("[{\"tag_name\":\"v1.5.0-test.9\",\"prerelease\":true},{\"tag_name\":\"v1.5.0\"}]", true, &r));
    CHECK_EQ(r.version, std::string("1.5.0"));
}

TEST(update_state_channel_and_assets)
{
    const std::string path = statePath("channel");
    State s;
    s.testChannel = true;
    s.latestChannel = "test";
    s.latestVersion = "1.5.0-test.7";
    Asset a;
    a.name = "MechCommander2-1.5.0-test.7-windows-x64.zip";
    a.size = 600000000;
    a.url = "https://github.com/hyouka0904/mc2/releases/download/v1.5.0-test.7/x.zip";
    s.latestAssets.push_back(a);
    CHECK(saveState(path, s));
    State t;
    CHECK(loadState(path, &t));
    CHECK(t.testChannel);
    CHECK_EQ(t.latestChannel, std::string("test"));
    CHECK_EQ(t.latestAssets.size(), (size_t)1);
    CHECK_EQ(t.latestAssets[0].name, a.name);
    CHECK_EQ(t.latestAssets[0].size, a.size);
    CHECK_EQ(t.latestAssets[0].url, a.url);
    remove(path.c_str());
}

TEST(update_sha256)
{
    CHECK_EQ(sha256Hex("", 0), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    CHECK_EQ(sha256Hex("abc", 3), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    const std::string m = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK_EQ(sha256Hex(m.data(), m.size()),
             std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    const std::string million(1000000, 'a');
    writeFile("unit_update_sha.bin", million);
    std::string hex;
    CHECK(sha256File("unit_update_sha.bin", &hex));
    CHECK_EQ(hex, std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    remove("unit_update_sha.bin");

    const std::string sums =
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad  a.zip\n"
        "E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855 *b.tar.gz\r\n";
    CHECK(findChecksum(sums, "a.zip", &hex));
    CHECK_EQ(hex.substr(0, 6), std::string("ba7816"));
    CHECK(findChecksum(sums, "b.tar.gz", &hex));
    CHECK_EQ(hex.substr(0, 6), std::string("e3b0c4"));
    CHECK(!findChecksum(sums, "a.zi", &hex));
    CHECK(!findChecksum(sums, "c.zip", &hex));
}

TEST(update_pick_asset)
{
    Release r;
    CHECK(parseReleases(kReleaseList, true, &r));
    Asset a;
    CHECK(pickAsset(r, InstallKind::WindowsPortable, &a));
    CHECK_EQ(a.name, std::string("MechCommander2-1.5.0-test.7-windows-x64.zip"));
    CHECK(pickAsset(r, InstallKind::LinuxTarball, &a));
    CHECK_EQ(a.name, std::string("MechCommander2-1.5.0-test.7-linux-x86_64.tar.gz"));
    CHECK(!pickAsset(r, InstallKind::WindowsInstaller, &a));
    CHECK(!pickAsset(r, InstallKind::None, &a));

#ifndef _WIN32
#ifndef __APPLE__
    // Linux: the AppImage wins; a tarball is recognised by its layout
    std::string root;
    CHECK(detectInstallKind("/x/usr/bin/", "/home/a/MC2.AppImage", &root) == InstallKind::LinuxAppImage);
    CHECK_EQ(root, std::string("/home/a/MC2.AppImage"));
    makeDir("unit_update_tar");
    makeDir("unit_update_tar/usr");
    makeDir("unit_update_tar/usr/bin");
    makeDir("unit_update_tar/usr/share");
    makeDir("unit_update_tar/usr/share/mechcommander2");
    writeFile("unit_update_tar/mc2", "#!/bin/sh\n");
    CHECK(detectInstallKind("unit_update_tar/usr/bin", "", &root) == InstallKind::LinuxTarball);
    CHECK_EQ(root, std::string("unit_update_tar/"));
    CHECK(detectInstallKind("/usr/bin/", "", &root) == InstallKind::None);
#endif
#endif
}

TEST(update_extract_zip)
{
    const std::string dest = "unit_update_zipdest";
    std::error_code ec;
    std::filesystem::remove_all(dest, ec); // from an earlier run
    makeDir(dest);
    makeDir(dest + "/data");
    writeFile(dest + "/mc2.exe", "old exe");
    writeFile(dest + "/keep.txt", "untouched");
    const std::string big(200000, 'x');
    writeFile("unit_update.zip", makeZip({{"Top/mc2.exe", "new exe"},
                                          {"Top/data/missions.fst", big},
                                          {"Top/../evil.txt", "no"},
                                          {"Top/sub/dir/file.txt", "deep"}}));
    std::vector<std::string> old;
    std::string err;
    CHECK(extractZip("unit_update.zip", dest, true, &old, &err));
    CHECK_EQ(err, std::string());
    CHECK_EQ(readFile(dest + "/mc2.exe"), std::string("new exe"));
    CHECK_EQ(readFile(dest + "/data/missions.fst"), big);
    CHECK_EQ(readFile(dest + "/sub/dir/file.txt"), std::string("deep"));
    CHECK_EQ(readFile(dest + "/keep.txt"), std::string("untouched"));
    CHECK(!exists("evil.txt"));
    CHECK(!exists(dest + "/mc2.exe.mc2new"));
    CHECK_EQ(old.size(), (size_t)1);
    CHECK_EQ(readFile(old[0]), std::string("old exe"));

    // A damaged archive changes nothing
    std::string zip = readFile("unit_update.zip");
    zip[zip.size() / 2] ^= 0x55;
    zip[zip.size() / 2 + 1] ^= 0x55;
    writeFile("unit_update_bad.zip", zip.substr(0, zip.size() - 30));
    CHECK(!extractZip("unit_update_bad.zip", dest, true, &old, &err));
    CHECK(!err.empty());
    CHECK_EQ(readFile(dest + "/mc2.exe"), std::string("new exe"));
    remove("unit_update.zip");
    remove("unit_update_bad.zip");
}

TEST(update_extract_tar_gz)
{
    const std::string dest = "unit_update_tgzdest";
    std::error_code ec;
    std::filesystem::remove_all(dest, ec); // from an earlier run
    makeDir(dest);
    writeFile(dest + "/mc2", "old launcher");
    const std::string longName = "Top/usr/share/mechcommander2/" + std::string(90, 'n') + ".txt";
    std::vector<TarEntry> entries;
    entries.push_back({"Top/", "", '5', "", 0755});
    entries.push_back({"Top/mc2", "#!/bin/sh\nnew\n", '0', "", 0755});
    entries.push_back({longName, "long", '0', "", 0644});
    entries.push_back({"Top/../escape.txt", "no", '0', "", 0644});
#ifndef _WIN32
    entries.push_back({"Top/AppRun", "", '2', "usr/bin/mc2", 0777});
#endif
    writeGz("unit_update.tar.gz", makeTar(entries));
    std::vector<std::string> old;
    std::string err;
    CHECK(extractTarGz("unit_update.tar.gz", dest, true, &old, &err));
    CHECK_EQ(err, std::string());
    CHECK_EQ(readFile(dest + "/mc2"), std::string("#!/bin/sh\nnew\n"));
    CHECK_EQ(readFile(dest + "/" + longName.substr(4)), std::string("long"));
    CHECK(!exists("escape.txt"));
    CHECK_EQ(old.size(), (size_t)1);
#ifndef _WIN32
    struct stat st;
    CHECK(stat((dest + "/mc2").c_str(), &st) == 0 && (st.st_mode & 0100));
    char link[256] = {0};
    CHECK(readlink((dest + "/AppRun").c_str(), link, sizeof(link) - 1) > 0);
    CHECK_EQ(std::string(link), std::string("usr/bin/mc2"));
#endif
    // Truncated: nothing changes
    const std::string gz = readFile("unit_update.tar.gz");
    writeFile("unit_update_bad.tar.gz", gz.substr(0, gz.size() / 2));
    CHECK(!extractTarGz("unit_update_bad.tar.gz", dest, true, &old, &err));
    CHECK_EQ(readFile(dest + "/mc2"), std::string("#!/bin/sh\nnew\n"));
    remove("unit_update.tar.gz");
    remove("unit_update_bad.tar.gz");
}

TEST(update_download)
{
    TinyServer server;
    CHECK(server.start());
    std::string payload(3 * 1024 * 1024 + 17, '\0');
    for (size_t i = 0; i < payload.size(); ++i)
        payload[i] = (char)(i * 31 + (i >> 9));
    server.routes["/pkg.zip"] = payload;
    std::atomic<int64_t> got{0};
    std::string err;
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_dl.bin", &got, nullptr, &err));
    CHECK_EQ(got.load(), (int64_t)payload.size());
    std::string hex;
    CHECK(sha256File("unit_update_dl.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    // Errors remove the file
    CHECK(!httpDownload(server.url("/missing"), "unit_update_dl2.bin", &got, nullptr, &err));
    CHECK(err.find("404") != std::string::npos);
    CHECK(!exists("unit_update_dl2.bin"));
    CHECK(!exists("unit_update_dl2.bin.url"));
    // A cancel (the game closes) keeps what came so far for the next try
    std::atomic<bool> cancel{true};
    CHECK(!httpDownload(server.url("/pkg.zip"), "unit_update_dl3.bin", &got, &cancel, &err));
    CHECK(exists("unit_update_dl3.bin.url"));
    discardPartial("unit_update_dl3.bin");
    CHECK(!exists("unit_update_dl3.bin"));
    CHECK(!exists("unit_update_dl3.bin.url"));
    CHECK(!exists("unit_update_dl.bin.url"));
    remove("unit_update_dl.bin");
}

// A connection that drops halfway (another network) is tried again and the
// download goes on from where it stopped.
TEST(update_download_resumes)
{
    setDownloadRetry(5, 50, 100, 5);
    TinyServer server;
    CHECK(server.start());
    std::string payload(1024 * 1024 + 5, '\0');
    for (size_t i = 0; i < payload.size(); ++i)
        payload[i] = (char)(i * 7 + (i >> 11));
    server.routes["/pkg.zip"] = payload;
    std::atomic<int64_t> got{0};
    std::string err, hex;

    server.dropAfter = 300000;
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK_EQ(got.load(), (int64_t)payload.size());
    CHECK(sha256File("unit_update_resume.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    CHECK_EQ(server.rangeLog.size(), (size_t)2);
    if (server.rangeLog.size() == 2) {
        CHECK_EQ(server.rangeLog[0], std::string());
        CHECK_EQ(server.rangeLog[1], std::string("300000-"));
    }

    // A server without ranges sends everything again: the file starts over
    server.rangeLog.clear();
    server.ranges = false;
    server.dropAfter = 200000;
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK_EQ(got.load(), (int64_t)payload.size());
    CHECK(sha256File("unit_update_resume.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    CHECK_EQ(server.rangeLog.size(), (size_t)2);

    // A connection that stalls (no data, not closed) is dropped and resumed
    server.rangeLog.clear();
    server.ranges = true;
    setDownloadRetry(5, 50, 100, 2);
    server.hold = true;
    server.dropAfter = 100000;
    const auto t0 = std::chrono::steady_clock::now();
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(20));
    CHECK(sha256File("unit_update_resume.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    CHECK_EQ(server.rangeLog.size(), (size_t)2);
    if (server.rangeLog.size() == 2)
        CHECK_EQ(server.rangeLog[1], std::string("100000-"));

    // Out of retries: the bytes stay, and the next download of the same URL
    // (after a restart of the game) asks only for the rest
    server.rangeLog.clear();
    setDownloadRetry(1, 50, 100, 5);
    server.dropAfter = 400000;
    remove("unit_update_resume.bin");
    CHECK(!httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK(exists("unit_update_resume.bin"));
    CHECK(exists("unit_update_resume.bin.url"));
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK_EQ(got.load(), (int64_t)payload.size());
    CHECK(sha256File("unit_update_resume.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    CHECK_EQ(server.rangeLog.size(), (size_t)2);
    if (server.rangeLog.size() == 2)
        CHECK_EQ(server.rangeLog[1], std::string("400000-"));
    CHECK(!exists("unit_update_resume.bin.url"));
    // Bytes left by another URL (an older release) are not reused
    {
        FILE* f = fopen("unit_update_resume.bin", "wb");
        fputs("stale", f);
        fclose(f);
        f = fopen("unit_update_resume.bin.url", "wb");
        fputs("http://old/pkg.zip", f);
        fclose(f);
    }
    server.rangeLog.clear();
    CHECK(httpDownload(server.url("/pkg.zip"), "unit_update_resume.bin", &got, nullptr, &err));
    CHECK(sha256File("unit_update_resume.bin", &hex));
    CHECK_EQ(hex, sha256Hex(payload.data(), payload.size()));
    CHECK_EQ(server.rangeLog.size(), (size_t)1);
    if (!server.rangeLog.empty())
        CHECK_EQ(server.rangeLog[0], std::string());
    setDownloadRetry(5, 50, 100, 2);

    // A missing file is not tried again
    server.rangeLog.clear();
    CHECK(!httpDownload(server.url("/gone"), "unit_update_resume2.bin", &got, nullptr, &err));
    CHECK_EQ(server.rangeLog.size(), (size_t)1);
    CHECK(!exists("unit_update_resume2.bin"));
    CHECK(!downloadReconnecting());
    remove("unit_update_resume.bin");
    setDownloadRetry(40, 2000, 30000, 20);
}

// The block map's checksum is the one scripts/blockmap.py writes.
TEST(update_block_weak_matches_script)
{
    std::string d(65536, '\0');
    for (size_t i = 0; i < d.size(); ++i)
        d[i] = (char)((i * 37 + (i >> 7)) & 255);
    CHECK_EQ(blockWeak(d.data(), d.size()), 0xc0008000u);
    CHECK_EQ(blockWeak("MechCommander", 13), 0x22570513u);
}

namespace {
// What scripts/blockmap.py writes, for the tests.
std::string makeBlockMap(const std::string& file, uint32_t bs)
{
    std::string m = "MC2BLOCKMAP1\n";
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) m += (char)(v >> (8 * i)); };
    const uint64_t size = file.size();
    const uint32_t count = (uint32_t)((size + bs - 1) / bs);
    put32((uint32_t)size);
    put32((uint32_t)(size >> 32));
    put32(bs);
    put32(count);
    for (uint32_t i = 0; i < count; ++i) {
        const size_t n = (std::min<size_t>)(bs, file.size() - (size_t)i * bs);
        put32(blockWeak(file.data() + (size_t)i * bs, n));
        const std::string h = sha256Hex(file.data() + (size_t)i * bs, n);
        for (int k = 0; k < 16; ++k)
            m += (char)std::stoi(h.substr(k * 2, 2), nullptr, 16);
    }
    return m;
}
} // namespace

// An AppImage update downloads only the blocks it does not have: content
// that moved, changed or is new comes over the network, the rest from the
// old file.
TEST(update_block_update)
{
    setDownloadRetry(3, 50, 100, 5);
    const uint32_t bs = 4096;
    std::string oldFile(300 * 1024 + 123, '\0');
    unsigned x = 12345;
    for (char& c : oldFile) {
        x = x * 1103515245u + 12345u;
        c = (char)(x >> 16);
    }
    // new = old with 1000 bytes inserted near the start (everything after
    // moves), 5000 bytes changed in the middle, 7000 new bytes at the end
    std::string newFile = oldFile.substr(0, 10000) + std::string(1000, 'A') + oldFile.substr(10000);
    for (size_t i = 150000; i < 155000; ++i)
        newFile[i] = (char)(newFile[i] ^ 0x5a);
    newFile += std::string(7000, 'Z');
    std::ofstream("unit_update_old.AppImage", std::ios::binary).write(oldFile.data(), (std::streamsize)oldFile.size());

    BlockMap map;
    CHECK(!parseBlockMap("garbage", &map));
    std::string mapData = makeBlockMap(newFile, bs);
    CHECK(parseBlockMap(mapData, &map));
    CHECK_EQ(map.size, (int64_t)newFile.size());
    CHECK(!parseBlockMap(mapData.substr(0, mapData.size() - 1), &map));
    CHECK(parseBlockMap(mapData, &map));

    std::vector<int64_t> where;
    CHECK(findBlocks("unit_update_old.AppImage", map, &where, nullptr));
    const int64_t fetch = blockBytesToFetch(map, where);
    // the changed areas: ~2 blocks at the insertion, ~3 in the middle, ~2 at the end
    CHECK(fetch > 0);
    CHECK(fetch <= 10 * (int64_t)bs);

    TinyServer server;
    CHECK(server.start());
    server.routes["/new.AppImage"] = newFile;
    std::atomic<int64_t> got{0};
    std::string err;
    CHECK(buildFromBlocks("unit_update_old.AppImage", map, where, server.url("/new.AppImage"), "unit_update_new.AppImage",
                          &got, nullptr, &err));
    std::string hex;
    CHECK(sha256File("unit_update_new.AppImage", &hex));
    CHECK_EQ(hex, sha256Hex(newFile.data(), newFile.size()));
    CHECK(got.load() >= fetch);
    CHECK(got.load() <= fetch + 8 * (int64_t)bs); // small gaps are fetched with their neighbours

    // A server that ignores ranges: fails and leaves nothing behind
    server.ranges = false;
    CHECK(!buildFromBlocks("unit_update_old.AppImage", map, where, server.url("/new.AppImage"),
                           "unit_update_new2.AppImage", &got, nullptr, &err));
    CHECK(!exists("unit_update_new2.AppImage"));
    // A server with other content: the blocks do not match the map
    server.ranges = true;
    server.routes["/new.AppImage"] = std::string(newFile.size(), 'Q');
    CHECK(!buildFromBlocks("unit_update_old.AppImage", map, where, server.url("/new.AppImage"),
                           "unit_update_new2.AppImage", &got, nullptr, &err));
    CHECK(err.find("does not match") != std::string::npos);
    CHECK(!exists("unit_update_new2.AppImage"));

    // Same file: nothing to fetch
    CHECK(parseBlockMap(makeBlockMap(oldFile, bs), &map));
    CHECK(findBlocks("unit_update_old.AppImage", map, &where, nullptr));
    CHECK_EQ(blockBytesToFetch(map, where), (int64_t)0);
    remove("unit_update_old.AppImage");
    remove("unit_update_new.AppImage");
    setDownloadRetry(40, 2000, 30000, 20);
}

TEST(update_test_channel_check)
{
#ifdef _WIN32
    _putenv("MC2_NO_UPDATE_CHECK=");
    _putenv("MC2_UPDATE_URL=");
#else
    unsetenv("MC2_NO_UPDATE_CHECK");
    unsetenv("MC2_UPDATE_URL");
#endif
    TinyServer server;
    CHECK(server.start());
    server.body = kReleaseList;
    const std::string path = statePath("testchannel");
    Config cfg;
    cfg.currentVersion = "1.4.0";
    cfg.url = server.url("/releases");
    cfg.statePath = path;
    cfg.now = 1700000000;

    // Stable: 1.4.0 is the newest release, nothing to do
    resetForTests();
    startCheck(cfg);
    waitForCheck();
    CHECK(status() == Status::UpToDate);
    CHECK(!testChannel());

    // Turning the option on checks again at once and finds the test version
    setTestChannel(true);
    waitForCheck();
    CHECK(testChannel());
    CHECK(status() == Status::Available);
    CHECK_EQ(available().version, std::string("1.5.0-test.7"));
    CHECK(available().prerelease);
    CHECK_EQ(available().assets.size(), (size_t)3);
    State s;
    CHECK(loadState(path, &s));
    CHECK(s.testChannel);
    CHECK_EQ(s.latestChannel, std::string("test"));
    CHECK_EQ(s.latestAssets.size(), (size_t)3);

    // The test channel asks at every start (no once-a-day cache)
    const int before = server.requests.load();
    resetForTests();
    cfg.now += 60;
    startCheck(cfg);
    waitForCheck();
    CHECK_EQ(server.requests.load(), before + 1);
    CHECK(status() == Status::Available);

    // Back to stable: the cached test answer is not used
    setTestChannel(false);
    waitForCheck();
    CHECK(status() == Status::UpToDate);
    CHECK_EQ(updatesDir(), std::string("./updates"));
    remove(path.c_str());
    resetForTests();
}

// Options: Back to the latest stable version from a test version
TEST(update_switch_to_stable)
{
#ifdef _WIN32
    _putenv("MC2_NO_UPDATE_CHECK=");
    _putenv("MC2_UPDATE_URL=");
#else
    unsetenv("MC2_NO_UPDATE_CHECK");
    unsetenv("MC2_UPDATE_URL");
#endif
    CHECK(isTestVersion("1.5.0-test.7"));
    CHECK(!isTestVersion("1.4.0"));
    CHECK(!isTestVersion("dev"));

    TinyServer server;
    CHECK(server.start());
    server.body = kReleaseList;
    const std::string path = statePath("tostable");
    Config cfg;
    cfg.currentVersion = "1.5.0-test.7";
    cfg.url = server.url("/releases");
    cfg.statePath = path;
    cfg.now = 1700000000;

    // The newest test version runs: nothing newer on either channel
    resetForTests();
    startCheck(cfg);
    waitForCheck();
    setTestChannel(true);
    waitForCheck();
    CHECK(status() == Status::UpToDate);
    CHECK(!switchingToStable());

    // Back to stable offers 1.4.0 although it is older
    switchToStable();
    waitForCheck();
    CHECK(switchingToStable());
    CHECK(!testChannel());
    CHECK(status() == Status::Available);
    CHECK_EQ(available().version, std::string("1.4.0"));
    CHECK(!available().prerelease);

    // A stable version that runs has nothing to go back to
    resetForTests();
    cfg.currentVersion = "1.4.0";
    startCheck(cfg);
    waitForCheck();
    switchToStable();
    waitForCheck();
    CHECK(status() == Status::UpToDate);
    remove(path.c_str());
    resetForTests();
}

namespace {

std::string hexOf(const std::string& s) { return sha256Hex(s.data(), s.size()); }

// ["path",size,"sha256",exec]
std::string fileJson(const std::string& path, const std::string& content, int exec = 0)
{
    return "[\"" + path + "\"," + std::to_string(content.size()) + ",\"" + hexOf(content) + "\"," +
           std::to_string(exec) + "]";
}

} // namespace

TEST(update_parse_manifest)
{
    const std::string a(64, 'a');
    Manifest m;
    CHECK(parseManifest("{\"format\":1,\"version\":\"1.2.3\",\"parts\":[{\"name\":\"p.zip\",\"size\":10,"
                        "\"sha256\":\"" + a + "\",\"dest\":\"usr/share/x/\",\"files\":[[\"bin/mc2\",5,\"" + a +
                            "\",1],[\"data/a.txt\",0,\"" + a + "\",0]]}]}",
                        &m));
    CHECK_EQ(m.version, std::string("1.2.3"));
    CHECK_EQ(m.parts.size(), (size_t)1);
    CHECK_EQ(m.parts[0].dest, std::string("usr/share/x/"));
    CHECK_EQ(m.parts[0].files.size(), (size_t)2);
    CHECK(m.parts[0].files[0].exec);
    CHECK(!m.parts[0].files[1].exec);
    CHECK_EQ(m.parts[0].files[0].size, (int64_t)5);
    // Paths that leave the game folder, bad hashes, other formats
    auto one = [&](const std::string& dest, const std::string& path, const std::string& sha) {
        return parseManifest("{\"format\":1,\"parts\":[{\"name\":\"p.zip\",\"size\":1,\"sha256\":\"" + a +
                                 "\",\"dest\":\"" + dest + "\",\"files\":[[\"" + path + "\",1,\"" + sha + "\"]]}]}",
                             nullptr);
    };
    CHECK(one("", "ok/file", a));
    CHECK(!one("", "../evil", a));
    CHECK(!one("", "a/../../evil", a));
    CHECK(!one("", "/etc/passwd", a));
    CHECK(!one("", "C:/x", a));
    CHECK(!one("../", "x", a));
    CHECK(!one("sub", "x", a)); // a folder ends with '/'
    CHECK(!one("", "x", std::string(64, 'A')));
    CHECK(!one("", "x", "abc"));
    CHECK(!parseManifest("{\"format\":2,\"parts\":[]}", nullptr));
    CHECK(!parseManifest("[]", nullptr));
    CHECK_EQ(manifestSuffix(InstallKind::LinuxTarball), std::string("-linux-x86_64-manifest.json"));
    CHECK_EQ(manifestSuffix(InstallKind::WindowsInstaller), std::string("-windows-x64-manifest.json"));
    CHECK_EQ(manifestSuffix(InstallKind::LinuxAppImage), std::string());
}

TEST(update_parts_changed_and_apply)
{
    const std::string root = "unit_update_parts";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    makeDir(root);
    makeDir(root + "/usr");
    makeDir(root + "/usr/share");
    makeDir(root + "/usr/share/mc2");
    makeDir(root + "/usr/share/mc2/data");
    // Installed: an old program, data that is already current
    writeFile(root + "/mc2", "old program");
    writeFile(root + "/readme.txt", "same readme");
    writeFile(root + "/usr/share/mc2/big.fst", std::string(100000, 'b'));
    writeFile(root + "/usr/share/mc2/data/a.txt", "data a");
    // The new release
    const std::string prog = "new program", readme = "same readme", added = "a new file";
    const std::string big(100000, 'b'), da = "data a";
    const std::string progZip = makeZip({{"mc2", prog}, {"readme.txt", readme}, {"lib/added.so", added}});
    const std::string dataZip = makeZip({{"big.fst", big}, {"data/a.txt", da}});
    writeFile("unit_update_prog.zip", progZip);
    writeFile("unit_update_data.zip", dataZip);
    const std::string json =
        "{\"format\":1,\"version\":\"2.0.0\",\"parts\":["
        "{\"name\":\"prog.zip\",\"size\":" + std::to_string(progZip.size()) + ",\"sha256\":\"" + hexOf(progZip) +
        "\",\"dest\":\"\",\"files\":[" + fileJson("mc2", prog, 1) + "," + fileJson("readme.txt", readme) + "," +
        fileJson("lib/added.so", added) + "]},"
        "{\"name\":\"data.zip\",\"size\":" + std::to_string(dataZip.size()) + ",\"sha256\":\"" + hexOf(dataZip) +
        "\",\"dest\":\"usr/share/mc2/\",\"files\":[" + fileJson("big.fst", big) + "," + fileJson("data/a.txt", da) +
        "]}]}";
    Manifest m;
    CHECK(parseManifest(json, &m));
    const std::string cache = "unit_update_filehash.txt";
    remove(cache.c_str());
    // Files written long ago go into the hash cache; fresh ones are hashed again
    const auto past = std::filesystem::file_time_type::clock::now() - std::chrono::hours(1);
    std::filesystem::last_write_time(root + "/usr/share/mc2/big.fst", past, ec);
    std::vector<std::vector<PartFile>> changed = changedFiles(m, root, cache);
    CHECK(readFile(cache).find("big.fst") != std::string::npos);
    CHECK(readFile(cache).find("a.txt") == std::string::npos);
    CHECK_EQ(changed.size(), (size_t)2);
    CHECK_EQ(changed[0].size(), (size_t)2); // mc2 (other content), lib/added.so (missing)
    CHECK_EQ(changed[1].size(), (size_t)0); // the data part is not needed
    CHECK(exists(cache));

    // A wrong hash in the plan: nothing changes
    std::vector<PartInstall> bad = {{"unit_update_prog.zip", "", changed[0]}};
    bad[0].files[0].sha256 = std::string(64, '0');
    std::vector<std::string> old;
    std::string err;
    CHECK(!applyParts(root, bad, &old, &err));
    CHECK(!err.empty());
    CHECK_EQ(readFile(root + "/mc2"), std::string("old program"));
    CHECK(!exists(root + "/mc2.mc2new"));
    CHECK(!exists(root + "/lib/added.so"));

    // A file the part does not have: nothing changes
    std::vector<PartInstall> missing = {{"unit_update_data.zip", "", changed[0]}};
    CHECK(!applyParts(root, missing, &old, &err));
    CHECK_EQ(readFile(root + "/mc2"), std::string("old program"));

    std::vector<PartInstall> plan = {{"unit_update_prog.zip", "", changed[0]}};
    err.clear();
    CHECK(applyParts(root, plan, &old, &err));
    CHECK_EQ(err, std::string());
    CHECK_EQ(readFile(root + "/mc2"), prog);
    CHECK_EQ(readFile(root + "/lib/added.so"), added);
    CHECK_EQ(readFile(root + "/readme.txt"), readme);
    CHECK_EQ(old.size(), (size_t)1);
    CHECK_EQ(readFile(old[0]), std::string("old program"));
#ifndef _WIN32
    struct stat st;
    CHECK(stat((root + "/mc2").c_str(), &st) == 0 && (st.st_mode & 0100));
    CHECK(stat((root + "/lib/added.so").c_str(), &st) == 0 && !(st.st_mode & 0100));
#endif
    // Up to date now (the cache must not hide the change)
    changed = changedFiles(m, root, cache);
    CHECK_EQ(changed[0].size() + changed[1].size(), (size_t)0);

    // An optional part (the mod studio) is updated only where it is installed
    {
        const std::string tool = "studio", toolZip = makeZip({{"tools/studio", tool}});
        const std::string opt = "{\"format\":1,\"version\":\"2.0.0\",\"parts\":[{\"name\":\"studio.zip\",\"size\":" +
                                std::to_string(toolZip.size()) + ",\"sha256\":\"" + hexOf(toolZip) +
                                "\",\"dest\":\"\",\"optional\":true,\"files\":[" + fileJson("tools/studio", tool, 1) + "]}]}";
        Manifest om;
        CHECK(parseManifest(opt, &om));
        CHECK(om.parts[0].optional);
        CHECK_EQ(changedFiles(om, root)[0].size(), (size_t)0); // not installed: left out
        std::filesystem::create_directories(root + "/tools", ec);
        writeFile(root + "/tools/studio", "old studio");
        CHECK_EQ(changedFiles(om, root)[0].size(), (size_t)1); // installed: updated
        std::filesystem::remove_all(root + "/tools", ec);
    }

    // The helper's plan file, as the elevated process reads it
    writeFile(root + "/usr/share/mc2/data/a.txt", "damaged");
    changed = changedFiles(m, root, cache);
    CHECK_EQ(changed[1].size(), (size_t)1);
    const std::string planFile = "unit_update_plan.txt";
    std::vector<PartInstall> plan2 = {{"unit_update_data.zip", "usr/share/mc2/", changed[1]}};
    CHECK(writeApplyPlan(planFile, root, "2.0.0", plan2));
    CHECK_EQ(runApplyPlan(planFile), 0);
    CHECK_EQ(readFile(root + "/usr/share/mc2/data/a.txt"), da);
    CHECK(!exists(planFile + ".err"));
    writeFile(planFile, "not a plan");
    CHECK(runApplyPlan(planFile) != 0);
    CHECK(exists(planFile + ".err"));

    remove(planFile.c_str());
    remove((planFile + ".err").c_str());
    remove((planFile + ".old").c_str());
    remove(cache.c_str());
    remove("unit_update_prog.zip");
    remove("unit_update_data.zip");
}

// At start after an update: the files an install renamed (.mc2old) go, and
// so do downloaded packages of this version or older and block builds; a
// newer package (downloaded, not installed yet) and other files stay
TEST(update_cleanup_after_update)
{
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / "mc2_unit_cleanup";
    fs::remove_all(base);
    fs::create_directories(base / "updates");
    fs::create_directories(base / "game");
    auto touch = [](const fs::path& p) { std::ofstream(p.string().c_str()) << "x"; };
    const fs::path oldExe = base / "game" / "mc2.mc2old";
    const fs::path notOurs = base / "game" / "readme.txt";
    touch(oldExe);
    touch(notOurs);
    {
        std::ofstream list((base / "updates" / "cleanup.txt").string().c_str());
        list << oldExe.string() << "\r\n\n" << notOurs.string() << "\n";
    }
    const fs::path up = base / "updates";
    touch(up / "MechCommander2-1.4.0-linux-x86_64.tar.gz");     // older: goes
    touch(up / "MechCommander2-1.5.0-windows-x64.zip");         // this version: goes
    touch(up / "MechCommander2-1.6.0-linux-x86_64.tar.gz");     // newer: stays
    touch(up / "MechCommander2-1.6.0-linux-x86_64.AppImage.blocks"); // block build: goes
    touch(up / "MechCommander2-x-linux-x86_64.tar.gz");         // no version: goes
    touch(up / "update-state.txt");                             // not a package: stays

    setStatePath((base / "update.ini").string());
    cleanupAfterUpdate("1.5.0");

    CHECK(!fs::exists(oldExe));
    CHECK(fs::exists(notOurs));                 // only renamed files are removed
    CHECK(!fs::exists(up / "cleanup.txt"));     // nothing left to retry
    CHECK(!fs::exists(up / "MechCommander2-1.4.0-linux-x86_64.tar.gz"));
    CHECK(!fs::exists(up / "MechCommander2-1.5.0-windows-x64.zip"));
    CHECK(fs::exists(up / "MechCommander2-1.6.0-linux-x86_64.tar.gz"));
    CHECK(!fs::exists(up / "MechCommander2-1.6.0-linux-x86_64.AppImage.blocks"));
    CHECK(!fs::exists(up / "MechCommander2-x-linux-x86_64.tar.gz"));
    CHECK(fs::exists(up / "update-state.txt"));

    // A development version (no number): every package goes
    cleanupAfterUpdate("dev");
    CHECK(!fs::exists(up / "MechCommander2-1.6.0-linux-x86_64.tar.gz"));
    CHECK(fs::exists(up / "update-state.txt"));

    setStatePath("");
    fs::remove_all(base);
}
