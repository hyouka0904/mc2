//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef PREFS_H
#define PREFS_H

#ifndef MCLIB_H
#include"mclib.h"
#include <string>
#endif


// The player's settings (options.cfg) and the settings to reset to
// (orgprefs.cfg) live in the user data directory next to the saved games, so
// a read-only game directory (Program Files, AppImage, .app) works. Set by
// initUserPrefsPaths(), which also moves the files of older versions out of
// the game directory.
extern char gOptionsCfgPath[1024];
extern char gOrgPrefsCfgPath[1024];
void initUserPrefsPaths();
// language codes as in gos_language.h ("en", or a localization/<code> folder)
std::string preferredLanguage();
bool savePreferredLanguage(const std::string& language);

class CPrefs {
public:
	CPrefs();
	// pPath: a .cfg file; NULL = gOptionsCfgPath
	int load( const char* pPath = NULL );
	int save();
	int applyPrefs(bool bApplyResolution = 1);

	void setNewName( const char* pNewName );
	void setNewUnit( const char* pNewUnit );
	void setNewIP( const char* pNewIP );

public:
	long DigitalMasterVolume;
	long MusicVolume;
	long sfxVolume;
	long RadioVolume;
	long BettyVolume;

	bool useShadows;
	bool useWaterInterestTexture;
	bool useHighObjectDetail;

	long GameDifficulty;
	bool useUnlimitedAmmo;

	long renderer;
    int resolutionX;
    int resolutionY;

	bool fullScreen;
	long gammaLevel;
	bool useLeftRightMouseProfile; // if false, use old style commands
	long baseColor;
	long highlightColor;
	long faction;
	char insigniaFile[256];
	char unitName[10][256];
	char playerName[10][256];
	char ipAddresses[10][24];

	bool	pilotVideos;
	bool	useNonWeaponEffects;
	bool	useLocalShadows;
	bool	asyncMouse;
	long	fogPos;
	char	bitDepth; // 0 == 16, 1 == 32

	bool	saveTranscripts;
	bool	tutorials;
	long	modeTutorialsOff;	// M2 S6: bit per coop::GameMode, "don't ask again"

	bool	useGamepad;			// F10: a gamepad stands in for the mouse and keys
	long	gamepadCursorSpeed;	// F10: percent; 100 crosses the screen height in a second

};

extern CPrefs prefs;
#endif /*PREFS_H*/
