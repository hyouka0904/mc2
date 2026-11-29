// SPDX-License-Identifier: GPL-3.0-only
// Tests for the per-run log file (GameOS/gameos/utils/log_file.cpp).

#include "mc2test.h"

#include "utils/log_file.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {
struct TempDir {
    fs::path path;
    explicit TempDir(const char* tag)
    {
        path = fs::temp_directory_path() / (std::string("mc2_logfile_") + tag);
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void touch(const fs::path& p)
{
    FILE* f = fopen(p.string().c_str(), "wb");
    if (f)
        fclose(f);
}

std::string readFile(const fs::path& p)
{
    std::string s;
    if (FILE* f = fopen(p.string().c_str(), "rb")) {
        int c;
        while ((c = fgetc(f)) != EOF)
            s += (char)c;
        fclose(f);
    }
    return s;
}

int countLogs(const fs::path& dir)
{
    int n = 0;
    for (const auto& e : fs::directory_iterator(dir)) {
        const std::string name = e.path().filename().string();
        if (name.compare(0, 4, "mc2-") == 0 && name.size() > 4 && name.compare(name.size() - 4, 4, ".log") == 0)
            ++n;
    }
    return n;
}
} // namespace

TEST(prune_keeps_the_newest_runs)
{
    TempDir t("prune");
    const char* names[] = {"mc2-20260101-000000-1.log", "mc2-20260102-000000-1.log", "mc2-20260103-000000-1.log",
                           "mc2-20260104-000000-1.log", "mc2-20260105-000000-1.log", "mc2-20260106-000000-1.log"};
    for (const char* n : names)
        touch(t.path / n);
    touch(t.path / "notes.txt");
    const std::vector<std::string> removed = log_file::prune(t.path.string(), 4);
    // Room for the new run: three old logs stay
    CHECK_EQ((int)removed.size(), 3);
    CHECK_EQ(countLogs(t.path), 3);
    CHECK(!fs::exists(t.path / names[0]));
    CHECK(!fs::exists(t.path / names[2]));
    CHECK(fs::exists(t.path / names[3]));
    CHECK(fs::exists(t.path / names[5]));
    CHECK(fs::exists(t.path / "notes.txt")); // other files are left alone
}

TEST(prune_of_missing_folder_does_nothing)
{
    TempDir t("missing");
    CHECK(log_file::prune((t.path / "nope").string(), 5).empty());
}

TEST(new_name_has_date_and_pid)
{
    const std::string n = log_file::newName();
    CHECK(n.compare(0, 4, "mc2-") == 0);
    CHECK(n.size() > 20);
    CHECK(n.compare(n.size() - 4, 4, ".log") == 0);
}

TEST(start_copies_stdout_and_stderr)
{
    TempDir t("copy");
    const fs::path dir = t.path / "logs";
    for (int i = 0; i < 7; ++i) {
        char n[64];
        snprintf(n, sizeof(n), "mc2-2025010%d-000000-1.log", i);
        fs::create_directories(dir);
        touch(dir / n);
    }
    CHECK(log_file::start(dir.string(), 3));
    const std::string path = log_file::path();
    CHECK(!path.empty());
    fprintf(stderr, "log test: to stderr\n");
    printf("log test: to stdout ");
    printf("in two parts\n");
    fprintf(stderr, "no newline at the end");
    log_file::stop();
    CHECK(log_file::path().empty());
    CHECK_EQ(countLogs(dir), 3);
    const std::string text = readFile(path);
    CHECK(text.find("log started") != std::string::npos);
    CHECK(text.find("] log test: to stderr\n") != std::string::npos);
    CHECK(text.find("] log test: to stdout in two parts\n") != std::string::npos);
    CHECK(text.find("no newline at the end") != std::string::npos);
    // Output after stop still works and no longer goes to the file
    fprintf(stderr, "after stop\n");
    CHECK(readFile(path).find("after stop") == std::string::npos);
}
