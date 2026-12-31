//***************************************************************************
// The player's settings as one table: key in the file, default and range of
// each. Reading, writing and the change log all walk it, so a new setting is
// one line in prefsfile.cpp (and its member in CPrefs).
//***************************************************************************

#ifndef PREFSFILE_H
#define PREFSFILE_H

class CPrefs;
class FitIniFile;

namespace prefsfile {

// Every setting at its default, every name list empty.
void SetDefaults (CPrefs& prefs);

// From the file's [MechCommander2] block. What it lacks, or has out of
// range, gets its default.
void Read (CPrefs& prefs, FitIniFile& file);

void Write (const CPrefs& prefs, FitIniFile& file);

// One stderr line for each setting that differs, so a bug report shows what
// the player changed. Returns how many.
int LogChanges (const CPrefs& before, const CPrefs& after);

} // namespace prefsfile

#endif
