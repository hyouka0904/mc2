//***************************************************************************
// See prefsfile.h.
//***************************************************************************

#include "prefsfile.h"
#include "prefs.h"
#include "inifile.h"

#include <climits>
#include <cstdio>
#include <type_traits>

namespace prefsfile {
namespace {

const long kLowest = LONG_MIN, kHighest = LONG_MAX;
const char* const kBlock = "MechCommander2";
const int kNames = 10;

enum Shown { AS_NUMBER, AS_COLOR };

// The table. Prefs is CPrefs or const CPrefs; visit gets the key in the file,
// the name in the log, the value, its default, its range and how to show it.
template <class Prefs, class Visit>
void ForEachSetting (Prefs& p, Visit visit) {

#define SETTING(key, field, def)				visit(key, #field, p.field, def, kLowest, kHighest, AS_NUMBER)
#define SETTING_RANGE(key, field, def, lo, hi)	visit(key, #field, p.field, def, lo, hi, AS_NUMBER)
#define SETTING_COLOR(key, field, def)			visit(key, #field, p.field, def, kLowest, kHighest, AS_COLOR)

	SETTING("DigitalMasterVolume", DigitalMasterVolume, 255);
	SETTING("MusicVolume", MusicVolume, 64);
	SETTING("RadioVolume", RadioVolume, 64);
	SETTING("SFXVolume", sfxVolume, 64);
	SETTING("BettyVolume", BettyVolume, 64);

	SETTING("Shadows", useShadows, true);
	SETTING("DetailTexture", useWaterInterestTexture, true);
	SETTING("HighObjectDetail", useHighObjectDetail, true);

	SETTING("Difficulty", GameDifficulty, 1);
	SETTING("UnlimitedAmmo", useUnlimitedAmmo, true);

	SETTING_RANGE("Rasterizer", renderer, 0, 0, 3);
	SETTING("ResolutionX", resolutionX, 800);
	SETTING("ResolutionY", resolutionY, 600);
	SETTING("FullScreen", fullScreen, false);
	SETTING("Brightness", gammaLevel, 0);
	SETTING("useLeftRightMouseProfile", useLeftRightMouseProfile, true);

	SETTING_COLOR("BaseColor", baseColor, 0xffff7e00);
	SETTING_COLOR("Highlightcolor", highlightColor, 0xffff7e00);
	SETTING("faction", faction, 0);

	SETTING("PilotVideos", pilotVideos, true);
	SETTING("UseLocalShadows", useLocalShadows, true);
	SETTING("UseNonWeaponEffects", useNonWeaponEffects, false);
	SETTING("AsyncMouse", asyncMouse, false);
	SETTING("FogPos", fogPos, 50);
	SETTING("BitDepth", bitDepth, 32);

	SETTING("Tutorials", tutorials, true);
	SETTING("ModeTutorialsOff", modeTutorialsOff, 0);
	SETTING("UseGamepad", useGamepad, true);
	SETTING_RANGE("GamepadCursorSpeed", gamepadCursorSpeed, 100, 25, 400);

#undef SETTING
#undef SETTING_RANGE
#undef SETTING_COLOR
}

// The file marks each value with its type, so each type has its own calls
long ReadValue (FitIniFile& f, const char* key, long& v) { return f.readIdLong(key, v); }
long ReadValue (FitIniFile& f, const char* key, int& v)  { return f.readIdInt(key, v); }
long ReadValue (FitIniFile& f, const char* key, bool& v) { return f.readIdBoolean(key, v); }
long ReadValue (FitIniFile& f, const char* key, char& v) { return f.readIdChar(key, v); }

void WriteValue (FitIniFile& f, const char* key, long v) { f.writeIdLong(key, v); }
void WriteValue (FitIniFile& f, const char* key, int v)  { f.writeIdLong(key, v); }
void WriteValue (FitIniFile& f, const char* key, bool v) { f.writeIdBoolean(key, v); }
void WriteValue (FitIniFile& f, const char* key, char v) { f.writeIdChar(key, v); }

void ReadName (FitIniFile& f, const char* key, int i, char (&name)[256]) {
	char numbered[64];
	snprintf(numbered, sizeof(numbered), "%s%d", key, i);
	if (f.readIdString(numbered, name, 255) != NO_ERR)
		name[0] = 0;
}

void WriteName (FitIniFile& f, const char* key, int i, const char (&name)[256]) {
	char numbered[64];
	snprintf(numbered, sizeof(numbered), "%s%d", key, i);
	f.writeIdString(numbered, name);
}

} // namespace

//---------------------------------------------------------------------------
void SetDefaults (CPrefs& prefs) {

	ForEachSetting(prefs, [](const char*, const char*, auto& value, auto def, long, long, Shown) {
		value = (std::decay_t<decltype(value)>)def;
	});
	for (int i = 0; i < kNames; i++)
		prefs.playerName[i][0] = prefs.unitName[i][0] = prefs.ipAddresses[i][0] = 0;
	prefs.insigniaFile[0] = 0;
}

//---------------------------------------------------------------------------
void Read (CPrefs& prefs, FitIniFile& file) {

	SetDefaults(prefs);
	if (file.seekBlock(kBlock) != NO_ERR)
		return;

	ForEachSetting(prefs, [&](const char* key, const char*, auto& value, auto, long lo, long hi, Shown) {
		auto read = value;
		if ((ReadValue(file, key, read) == NO_ERR) && ((long)read >= lo) && ((long)read <= hi))
			value = read;
	});

	for (int i = 0; i < kNames; i++) {
		ReadName(file, "PlayerName", i, prefs.playerName[i]);
		ReadName(file, "UnitName", i, prefs.unitName[i]);
		ReadName(file, "IPAddress", i, prefs.ipAddresses[i]);
	}
	// the first versions had one of each, without a number
	char numbered[256];
	if (file.readIdString("PlayerName0", numbered, 255) != NO_ERR) {
		if (file.readIdString("PlayerName", prefs.playerName[0], 255) != NO_ERR)
			prefs.playerName[0][0] = 0;
		if (file.readIdString("UnitName", prefs.unitName[0], 255) != NO_ERR)
			prefs.unitName[0][0] = 0;
	}
	if (file.readIdString("InsigniaFile", prefs.insigniaFile, 255) != NO_ERR)
		prefs.insigniaFile[0] = 0;

	if (prefs.bitDepth && (prefs.renderer == 3))
		prefs.bitDepth = 16;
}

//---------------------------------------------------------------------------
void Write (const CPrefs& prefs, FitIniFile& file) {

	file.writeBlock(kBlock);
	ForEachSetting(prefs, [&](const char* key, const char*, const auto& value, auto, long, long, Shown) {
		WriteValue(file, key, value);
	});
	for (int i = 0; i < kNames; i++) {
		WriteName(file, "PlayerName", i, prefs.playerName[i]);
		WriteName(file, "UnitName", i, prefs.unitName[i]);
		WriteName(file, "IPAddress", i, prefs.ipAddresses[i]);
	}
	file.writeIdString("InsigniaFile", prefs.insigniaFile);
}

//---------------------------------------------------------------------------
int LogChanges (const CPrefs& before, const CPrefs& after) {

	const int kMaxSettings = 64;
	long was[kMaxSettings];
	int n = 0;
	ForEachSetting(before, [&](const char*, const char*, const auto& value, auto, long, long, Shown) {
		was[n++] = (long)value;
	});

	int i = 0, changed = 0;
	ForEachSetting(after, [&](const char*, const char* name, const auto& value, auto, long, long, Shown shown) {
		const long a = was[i++], b = (long)value;
		// the colour swatches add an opaque alpha byte to the stored colour
		const long mask = (shown == AS_COLOR) ? 0xffffffL : -1L;
		if ((a & mask) == (b & mask))
			return;
		fprintf(stderr, (shown == AS_COLOR) ? "options: %s %06lx -> %06lx\n" : "options: %s %ld -> %ld\n",
				name, a & mask, b & mask);
		changed++;
	});
	return changed;
}

} // namespace prefsfile
