//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include <cstdlib>
#include "gos_env.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <process.h>
#endif

#include"platform_io.h" // for _chmod()

#include"prefs.h"
#include "prefsfile.h"
#include "gos_language.h"
#include"gamesound.h"
#include"missiongui.h"

#include"soundsys.h"
#include"../res/resource.h"

extern SoundSystem *sndSystem;

extern long DigitalMasterVolume;
extern long MusicVolume;
extern long sfxVolume;
extern long RadioVolume;
extern long BettyVolume;
extern bool useShadows;
extern bool useLocalShadows;
extern bool useWaterInterestTexture;

extern bool useUnlimitedAmmo;
extern long GameDifficulty;
extern long renderer;
extern long resolutionX;
extern long resolutionY;
extern long gammaLevel;
extern bool useLeftRightMouseProfile;
extern bool useNonWeaponEffects;
extern bool useHighObjectDetail;

extern long GameVisibleVertices;

extern volatile bool mc2UseAsyncMouse;		//Should mouse draw and update in separate thread?



CPrefs::CPrefs() {
	prefsfile::SetDefaults( *this );
}

char gOptionsCfgPath[1024] = "options.cfg";
char gOrgPrefsCfgPath[1024] = "orgprefs.cfg";

void initUserPrefsPaths()
{
	static bool done = false;
	if (done)
		return;
	done = true;
	char dir[1024];
	if (!gos_GetUserDataDirectory(dir, sizeof(dir)))
		return; // keep the game directory
	S_snprintf(gOptionsCfgPath, sizeof(gOptionsCfgPath), "%s" PATH_SEPARATOR "options.cfg", dir);
	S_snprintf(gOrgPrefsCfgPath, sizeof(gOrgPrefsCfgPath), "%s" PATH_SEPARATOR "orgprefs.cfg", dir);
	// Older versions kept them in the game directory: take them along once
	struct _stat st;
	if (_stat(gOptionsCfgPath, &st) == -1 && _stat("options.cfg", &st) != -1)
	{
		CopyFile("options.cfg", gOptionsCfgPath, true);
		if (_stat("orgprefs.cfg", &st) != -1)
			CopyFile("orgprefs.cfg", gOrgPrefsCfgPath, true);
	}
}

static std::filesystem::path languagePath()
{
	char dir[1024];
	if (!gos_GetUserDataDirectory(dir, sizeof(dir)))
		return {};
	return std::filesystem::u8path(dir) / "language.cfg";
}

// The language saved in language.cfg, else MC2_LANGUAGE, if that language
// is installed (gos_language.h); English otherwise
std::string preferredLanguage()
{
	std::ifstream file(languagePath());
	std::string language;
	if (file >> language)
		return gos_LanguageInstalled(language.c_str()) ? language : GOS_DEFAULT_LANGUAGE;

	const char* environment = gos_Env(GosEnv::LANGUAGE);
	if (environment && gos_LanguageInstalled(environment))
		return environment;
	return GOS_DEFAULT_LANGUAGE;
}

bool savePreferredLanguage(const std::string& language)
{
	const auto path = languagePath();
	if (path.empty())
		return false;

	auto temporary = path;
#ifdef _WIN32
	const auto processId = _getpid();
#else
	const auto processId = getpid();
#endif
	temporary += ".tmp." + std::to_string(processId);
	std::ofstream file(temporary);
	file << language << '\n';
	file.close();
	std::error_code error;
	if (file)
	{
		std::filesystem::rename(temporary, path, error);
		if (!error)
			return true;
	}
	std::filesystem::remove(temporary, error);
	return false;
}

int CPrefs::load( const char* pPath ) {
	FitIniFile prefsFile;
	if ( prefsFile.open( pPath ? pPath : gOptionsCfgPath ) != NO_ERR )
		fprintf( stderr, "options: cannot read %s\n", pPath ? pPath : gOptionsCfgPath );
	prefsfile::Read( *this, prefsFile );
	MissionInterfaceManager::loadHotKeys( prefsFile );
	prefsFile.close();
	return 0;
}

int CPrefs::save() {
	char backupPath[1024 + 8];
	char originalPath[1024];
	
	strcpy( originalPath, gOptionsCfgPath );
	strcpy( backupPath, originalPath );
	strcat( backupPath,".old" );
	_chmod(originalPath, _S_IWRITE);
	_chmod(backupPath, _S_IWRITE);
	remove(backupPath);
	rename(originalPath, backupPath);

	FitIniFile prefsFile;
	if ( prefsFile.create( originalPath ) != NO_ERR )
	{
		gosASSERT( false );
		return -1;
	}
	prefsfile::Write( *this, prefsFile );
	MissionInterfaceManager::saveHotKeys( prefsFile );
	prefsFile.close();
	return 0;
}

int CPrefs::applyPrefs(bool applyRes) {
	if (soundSystem) {
		/*soundSystem doesn't seem to do anything*/
		soundSystem->setDigitalMasterVolume(this->DigitalMasterVolume);
		soundSystem->setSFXVolume(this->sfxVolume);
		soundSystem->setRadioVolume(this->RadioVolume);
		soundSystem->setMusicVolume(this->MusicVolume);
		soundSystem->setBettyVolume(this->BettyVolume);
	}

	if (sndSystem) {
		sndSystem->setDigitalMasterVolume(this->DigitalMasterVolume);
		sndSystem->setSFXVolume(this->sfxVolume);
		sndSystem->setRadioVolume(this->RadioVolume);
		sndSystem->setMusicVolume(this->MusicVolume);
		sndSystem->setBettyVolume(this->BettyVolume);
	}

	// At the start there is no sound system yet: its init() reads these
	::DigitalMasterVolume = this->DigitalMasterVolume;
	::MusicVolume = this->MusicVolume;
	::sfxVolume = this->sfxVolume;
	::RadioVolume = this->RadioVolume;
	::BettyVolume = this->BettyVolume;

	::useShadows = this->useShadows;
	::useLocalShadows = this->useLocalShadows;
	::useWaterInterestTexture = this->useWaterInterestTexture;

	::GameDifficulty = this->GameDifficulty;
	::useUnlimitedAmmo = this->useUnlimitedAmmo;

	::renderer = this->renderer;
	//::resolution = this->resolution;
	::resolutionX = this->resolutionX;
	::resolutionY = this->resolutionY;
	::gammaLevel = this->gammaLevel;
	mc2UseAsyncMouse = this->asyncMouse;
	::useLeftRightMouseProfile = this->useLeftRightMouseProfile;
	gos_SetGamepadOptions( this->useGamepad, this->gamepadCursorSpeed / 100.0f );
	::useNonWeaponEffects = this->useNonWeaponEffects;
	::useHighObjectDetail = this->useHighObjectDetail;

	int bitDepth = this->bitDepth;

	//Play with the fog distance.
	float fogPercent = float(fogPos) / 100.0f;
	Camera::MaxClipDistance = 3000.0f + (2000.0f * fogPercent);
	Camera::MinHazeDistance	= 2000.0f + (2000.0f * fogPercent);

	::GameVisibleVertices = 30 + (30 * fogPercent);

	if (land)
	{
		land->resetVisibleVertices(::GameVisibleVertices);
		land->update();
	}

	// The game always lays out its screens at 800x600 (menus, HUD, pause
	// menu, dialogs) and the frame is stretched to the window: the chosen
	// resolution only sizes the window, kept at 4:3 so nothing is distorted.
	// One size for menus and missions: no jump when a mission loads.
	gos_SetWindowSizeHint( resolutionY * 4 / 3, resolutionY );

	if ( applyRes )
	{
		long localRenderer = renderer;
		if ((renderer != 0) && (renderer != 3))
			localRenderer = 0;

		bool localFullScreen = fullScreen;
		bool localWindow = !fullScreen;
		if (Environment.fullScreen && fullScreen)
			localFullScreen = false;


        if (renderer == 3)
            gos_SetScreenMode(800, 600, bitDepth,0,0,0,true,localFullScreen,0,localWindow,0,localRenderer);
        else
            gos_SetScreenMode(800, 600, bitDepth,renderer,0,0,0,localFullScreen,0,localWindow,0,localRenderer);

	}

	return 0;
}

// Moves a name to the front of a list of recent ones; a new name takes the
// place of the first empty entry, or of the oldest one when the list is full
template <int N>
static void moveToFront( char (&list)[10][N], const char* pNew )
{
	if ( !pNew )
		return;
	const std::string name = pNew;	// it may be an entry of the list
	int i = 0;
	while ( i < 9 && list[i][0] && S_stricmp( name.c_str(), list[i] ) )
		i++;
	memmove( list[1], list[0], i * N );
	S_snprintf( list[0], N, "%s", name.c_str() );
}

void CPrefs::setNewName( const char* pNewName )
{
	moveToFront( playerName, pNewName );
}

void CPrefs::setNewIP( const char* pNewIP )
{
	moveToFront( ipAddresses, pNewIP );
}

void CPrefs::setNewUnit( const char* pNewUnit )
{
	moveToFront( unitName, pNewUnit );
}
