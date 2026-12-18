// SPDX-License-Identifier: GPL-3.0-only
// Bug report bundle (roadmap T1): one zip with what a bug report needs, made
// by `mc2 -report` or the Options button. It holds the newest run logs, the
// settings files, recorded replays and a short system description.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace report_bundle {

// How many of the newest logs and replays go in
const int kNewestLogs = 3;
const int kNewestReplays = 3;

// name in the zip, contents
typedef std::pair<std::string, std::string> Entry;

// What goes into the bundle from a user folder: logs/mc2-*.log (newest
// first), the *.cfg files in the folder itself and replays/* (newest first),
// plus system.txt with the given text.
std::vector<Entry> collect(const std::string& user_dir, const std::string& system_info);

// Writes the entries as a zip (deflated, UTF-8 names).
bool writeZip(const std::string& path, const std::vector<Entry>& entries, std::string* error);

// The program, the platform, processors, memory, display and graphics drivers.
std::string systemInfo();

// Where the bundle goes: MC2_REPORT_DIR, else the desktop, else the user folder.
std::string outputDir(const std::string& user_dir);

// File name for a bundle made now: mc2-report-YYYYMMDD-HHMMSS.zip
std::string newName();

// Collects and writes a bundle; returns its path, or empty with *error set.
std::string make(std::string* error);

} // namespace report_bundle
