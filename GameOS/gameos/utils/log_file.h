// SPDX-License-Identifier: GPL-3.0-only
// A log file for every run in <user dir>/logs, so players can send it with a
// bug report: everything written to stdout and stderr also goes there, each
// line with the time since start, plus the place of a crash. Only the newest
// few runs are kept.
#pragma once

#include <string>
#include <vector>

namespace log_file {

// How many logs stay in the folder (this run included)
const int kKeep = 5;

// Deletes the oldest mc2-*.log files in dir so that at most keep - 1 remain
// (the new run adds one). Returns the names it removed.
std::vector<std::string> prune(const std::string& dir, int keep);

// File name for a run started now: mc2-YYYYMMDD-HHMMSS-<pid>.log
std::string newName();

// Creates dir, prunes it and starts copying stdout / stderr into a new log
// there. Installs the crash handler. Returns false (and changes nothing)
// when the file cannot be written.
bool start(const std::string& dir, int keep = kKeep);

// Writes what is still pending, puts stdout / stderr back and closes the
// file. Called at exit; also before starting another process, which must not
// inherit the copy's pipes.
void stop();

// Path of the current log, empty when none
std::string path();

// Test scripts ('wait' in -input-script): the texts of every wait, in script
// order. Each printed line that holds the next text moves matched() on, so
// wait k (from 0) is met once matched() > k, also when its line came before
// the script got to it. Needs the copy running (start() succeeded).
void watch(const std::vector<std::string>& texts);
size_t matched();
bool running();

} // namespace log_file
