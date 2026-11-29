// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2MOD_CONVERT_H
#define MC2MOD_CONVERT_H

#include <map>
#include <string>

// Usage lines of the conversion commands.
const char* convertUsage();
// Runs one of them: exit status, 2 for bad arguments, -1 if `cmd` is not one.
int runConvertCommand(const std::string& cmd, int argc, char** argv);

#endif
