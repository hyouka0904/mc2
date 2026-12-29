//--------------------------------------------------------------------------
//
// And away we go.  MechCommander 2 -- Electric Boogaloo
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//-----------------------------------
// Include Files
#ifndef MCLIB_H
#include "replay.h"
#include "gen/mapinstall.h"
#include"mclib.h"
#endif

#ifndef MISSION_H
#include"mission.h"
#endif

#ifndef UNITDESG_H
#include"unitdesg.h"
#endif

#ifndef LOGISTICS_H
#include"logistics.h"
#endif

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

#ifndef SOUNDS_H
#include"sounds.h"
#endif

#ifndef MULTPLYR_H
#include"multplyr.h"
#endif

#ifndef TEAM_H
#include"team.h"
#endif

#ifndef VERSION_H
#include"version.h"
#endif

#ifndef TURRET_H
#include"turret.h"
#endif

#ifndef OPTIONSSCREENWRAPPER_H
#include"optionsscreenwrapper.h"
#endif

#ifndef GAMELOG_H
#endif

#ifndef LOGISTICSDIALOG_H
#include"logisticsdialog.h"
#endif

#ifndef PREFS_H
#include"prefs.h"
#include"fxoverride.h"
#endif

extern CPrefs prefs;

#include "../res/resource.h"

#include<gameos.hpp>
#include<toolos.hpp>
#include<stuff/stuff.hpp>
#include<mlr/mlr.hpp>
#include<gosfx/gosfxheaders.hpp>

#include "platform_str.h"
#include "botapi.h"

//------------------------------------------------------------------------------------------------------------
// MechCmdr2 Global Instances of Things
UserHeapPtr systemHeap = NULL;
UserHeapPtr guiHeap = NULL;

FastFile 	**fastFiles = NULL;
long 		numFastFiles = 0;
long		maxFastFiles = 0;

long GameDifficulty = 0;
long gammaLevel = 0;
extern long DigitalMasterVolume;
extern long MusicVolume;
extern long sfxVolume;
extern long RadioVolume;
extern long BettyVolume;
long resolutionX = 0;
long resolutionY = 0;
long renderer = 0;
long FilterState = gos_FilterNone;
bool quitGame = FALSE;
bool justStartMission = FALSE;
bool gamePaused = FALSE;
bool hasGuardBand = false;
bool canMultiTextureDetail = false;
bool useUnlimitedAmmo = true;
bool useLeftRightMouseProfile = true; // if false, use old style commands
extern bool useWaterInterestTexture;
extern bool useShadows;

extern bool aborted;

TimerManagerPtr timerManager = NULL;



// sebi:? num graphics cards?
//extern DWORD					NumDevices;


unsigned long systemHeapSize = 8192000;
unsigned long guiHeapSize = 1023999;
unsigned long logisticsHeapSize = 4095999;
unsigned long missionHeapSize = 3072000;
unsigned long spriteHeapSize = 8192000;

extern float ProcessorSpeed;
void __stdcall ExitGameOS();

HSTRRES gosResourceHandle = 0;
HGOSFONT3D gosFontHandle = 0;
float		gosFontScale = 1.0;
// sebi: whe the f**k should this be defined? It is not even used
//extern HGOSFONT3D	FontHandle;
HGOSFONT3D	FontHandle;

FloatHelpPtr globalFloatHelp = NULL;
unsigned long currentFloatHelp = 0;
float MaxMinUV = 8.0f;

DWORD BaseVertexColor = 0x00000000;		//This color is applied to all vertices in game as Brightness correction.

enum ProcType { CPU_UNKNOWN, CPU_PENTIUM, CPU_MMX, CPU_KATMAI };
ProcType Processor = CPU_PENTIUM;		//Needs to be set when GameOS supports ProcessorID -- MECHCMDR2
extern float frameRate;
void EnterWindowMode();

extern long MaxMoveGoalChecks;
extern bool useSound;
extern bool useMusic;
char missionName[1024];

extern char FileMissingString[];
extern char CDMissingString[];
extern char MissingTitleString[];

char* ExceptionGameMsg = NULL;


extern int TERRAIN_TXM_SIZE;
int ObjectTextureSize = 128;

extern unsigned int MultiPlayCommanderId;
extern bool	useRealLOS;


extern long GameVisibleVertices;

bool EULAShown = false;
SoundSystem* sndSystem;

// sebi: donot know where it used, probably in some closed source linked lib


OptionsScreenWrapper *optionsScreenWrapper = NULL;
bool bInvokeOptionsScreenFlag = false;


extern bool loadInMissionSave;
extern char CDInstallPath[];

extern float averageFrameRate;
extern long currentFrameNum;
extern float last30Frames[];


extern EString *g_textureCache_FilenameOfLastLoadedTexture;


//---------------------------------------------------------------------------

//---------------------------------------------------------------------------


void initDialogs()
{
	FullPathFileName path;
	path.init( artPath, "mcl_dialog", ".fit" );

	FitIniFile file;
	if ( NO_ERR != file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;
	}

	LogisticsOKDialog::init( file );
	file.close();

	path.init( artPath, "mcl_sm", ".fit" );

	if ( NO_ERR != file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;
	}

	LogisticsSaveDialog::init( file );
	file.close();

	path.init( artPath, "mcl_dialog_onebutton", ".fit" );
	if ( NO_ERR != file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;
	}

	LogisticsOneButtonDialog::init( file );

}

void endDialogs()
{
	if (LogisticsOKDialog::s_instance)
	{
		delete LogisticsOKDialog::s_instance;
		LogisticsOKDialog::s_instance = NULL;
	}

	if (LogisticsSaveDialog::s_instance)
	{
		delete LogisticsSaveDialog::s_instance;
		LogisticsSaveDialog::s_instance = NULL;
	}

	if (LogisticsOneButtonDialog::s_instance)
	{
		delete LogisticsOneButtonDialog::s_instance;
		LogisticsOneButtonDialog::s_instance = NULL;
	}

	if (LogisticsLegalDialog::s_instance)
	{
		delete LogisticsLegalDialog::s_instance;
		LogisticsLegalDialog::s_instance = NULL;
	}
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//***************************************************************************

char* __stdcall GetGameInformation() 
{
	return(ExceptionGameMsg);
}

//long cLoadString (HINSTANCE hInstance,  UINT uID, LPTSTR lpBuffer, int nBufferMax );

DWORD startTime;
DWORD endTime;

//---------------------------------------------------------------------------
void __stdcall UpdateRenderers()
{
	hasGuardBand = true;
	canMultiTextureDetail = (gos_GetMachineInformation(gos_Info_CanMultitextureDetail) != 0);

	//---------------------------------------------------------------------------------
	//Doesn't work.  Always returns 0 for TNT in Win2K build 2183 with 3.55 detonator
	//Assume worst case is +/- 8.0 for now.

	DWORD bColor = 0x0;
	if (eye && mission->isActive())
		bColor = eye->fogColor;

	gos_SetupViewport(1,1.0,1,bColor, 0.0, 0.0, 1.0, 1.0 );		//ALWAYS FULL SCREEN for now
	gos_SetRenderState( gos_State_Filter, gos_FilterBiLinear );

	gos_SetRenderState( gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha );

	gos_SetRenderState( gos_State_AlphaTest, TRUE );

	gos_SetRenderState( gos_State_Clipping, TRUE);

	gos_SetRenderState( gos_State_TextureAddress, gos_TextureClamp );

	gos_SetRenderState( gos_State_Dither, 1);


	//---------------------------------------------------------------------------------------
	// Tell the mission to render, the operation to render and the logistics to render here.
	if (mission && (!optionsScreenWrapper || optionsScreenWrapper->isDone() ) )
		mission->render();

	if (logistics)
	{
		float viewMulX, viewMulY, viewAddX, viewAddY;
		gos_GetViewport(&viewMulX, &viewMulY, &viewAddX, &viewAddY);
		userInput->setViewport(viewMulX,viewMulY,viewAddX,viewAddY);

		logistics->render();
	}

	if (optionsScreenWrapper && !optionsScreenWrapper->isDone() )
	{
		float viewMulX, viewMulY, viewAddX, viewAddY;
		gos_GetViewport(&viewMulX, &viewMulY, &viewAddX, &viewAddY);
		userInput->setViewport(viewMulX,viewMulY,viewAddX,viewAddY);

		optionsScreenWrapper->render();
	}

	//------------------------------------------------------------
	gos_SetRenderState( gos_State_Filter, gos_FilterNone );
	userInput->render();

}

//---------------------------------------------------------------------------
#define GAME_REG_KEY	 	"Software\\Microsoft\\Microsoft Games\\MechCommander2\\1.0"
typedef DWORD (*EBUPROC) (LPCTSTR lpRegKeyLocation, LPCTSTR lpEULAFileName, LPCSTR lpWarrantyFileName, BOOL fCheckForFirstRun);

bool FirstRunEula(void)
{
	return (true);
}


Stuff::MemoryStream *effectStream = NULL;
extern MidLevelRenderer::MLRClipper * theClipper;

bool gameStarted = false;
void __stdcall InitializeGameEngine()
{

	const std::string preferred = preferredLanguage();
	const char* language = preferred.c_str();
	fprintf(stderr, "language: %s\n", language);

	// gotta have this no matter what
	// looked up next to the executable, then in the game directory
#if defined(_WIN64)
	gosResourceHandle = gos_OpenResourceDLL("mc2res_64.dll", NULL, 0, language);
#elif defined(_WIN32)
	gosResourceHandle = gos_OpenResourceDLL("mc2res_32.dll", NULL, 0, language);
#elif defined(__APPLE__)
	gosResourceHandle = gos_OpenResourceDLL("libmc2res.dylib", NULL, 0, language);
#else
	gosResourceHandle = gos_OpenResourceDLL("libmc2res.so", NULL, 0, language);
#endif

	//Check for enough SwapFile Space FIRST!!!
	// In order to do that, we must force Win2K/XP to enlarge
	// its swapfile at the get go to insure goodness and that
	// the message does not come up during game run.
	DWORD testMemLength = 123000000;
	void *testMem = VirtualAlloc(NULL,testMemLength,MEM_COMMIT,PAGE_READWRITE);


	if (testMem)
		VirtualFree(testMem,testMemLength,MEM_RELEASE);

	cLoadString(IDS_MC2_FILEMISSING,FileMissingString,511);
	cLoadString(IDS_MC2_CDMISSING,CDMissingString,1023);
	cLoadString(IDS_MC2_MISSING_TITLE,MissingTitleString,255);

	if ( !EULAShown )
	{
		if ( !FirstRunEula() )
		{
			gos_TerminateApplication();
			return;
		}
	}

	//Check for sufficient hard Drive space where saves and settings go (the
	// user data directory: the game directory can be read-only, an AppImage
	// or a system install, and then reports no free space)
	char currentPath[1024];
	if ( !gos_GetUserDataDirectory( currentPath, sizeof(currentPath) ) )
		gos_GetCurrentPath( currentPath, 1023 );
	__int64 driveSpace = gos_GetDriveFreeSpace(currentPath);
	if (driveSpace < (20 * 1024 * 1024))
	{
		char title[256];
		char msg[2048];
		cLoadString(IDS_GAME_HDSPACE_ERROR,title,255);
		cLoadString(IDS_GAME_HDSPACE_MSG,msg,2047);
		DWORD result = MessageBox(NULL,msg,title,MB_OKCANCEL | MB_ICONWARNING);
		if (result == IDCANCEL)
			ExitGameOS();
	}

    //sebi: we are probably NOT Voodoo 3 

	initUserPrefsPaths();
	// First launch (no options.cfg yet). The original game ran a one-time
	// hardware check (the "sniffer") that
	// picked a settings preset and then quit, so the player had to start the
	// game again. Every current machine is above the top preset: start with
	// it and go on.
	if (!fileExists(gOptionsCfgPath))
	{
		CopyFile("hiprefs.cfg",gOrgPrefsCfgPath,true);
		CopyFile("hiprefs.cfg",gOptionsCfgPath,true);
	}

	//Seed the random Number generator.
	gos_srand(timeGetTime());

	//---------------------------------------------------------------------

	float doubleClickThreshold = 0.2f;
        //sebi :????
	//long dragThreshold = .016667;
	float dragThreshold = .016667f;

	Environment.Key_Exit=-1; // so escape doesn't kill your app

	//-------------------------------------------------------------
	// Find the CDPath in the registry and save it off so I can
	// look in CD Install Path for files.
	
	//Changed for the shared source release, just set to current directory
	// The "CD" is the game directory itself on every platform. Nothing
	// asks for a CD any more: a missing file is just not found.
	strcpy(CDInstallPath,"./");

	//--------------------------------------------------------------
	// Start the SystemHeap and globalHeapList
	globalHeapList = new HeapList;
	gosASSERT(globalHeapList != NULL);

	globalHeapList->init();
	globalHeapList->update();		//Run Instrumentation into GOS Debugger Screen

	systemHeap = new UserHeap;
	gosASSERT(systemHeap != NULL);

	systemHeap->init(systemHeapSize,"SYSTEM");

	//Start finding the Leaks

	//Check for OrgPrefs.cfg.  If this file is not present,
	// We need to create it because sniffer didn't run.
	// Create a new prefs.cfg, too.  This way, we can easily restore
	// them to a running state if they screw up their prefs.
	// All they have to do is delete the orgprefs.cfg file.
	// OR re-install!!
	//
	// ALWAYS use minPrefs.cfg here!
	if (!fileExists(gOrgPrefsCfgPath))
	{
		CopyFile("minprefs.cfg",gOrgPrefsCfgPath,true);
		CopyFile("minprefs.cfg",gOptionsCfgPath,true);
	}

	//--------------------------------------------------------------
	// Read in System.CFG
	FitIniFilePtr systemFile = new FitIniFile;

#ifdef _DEBUG
	long systemOpenResult = 
#endif
		systemFile->open("system.cfg");
		   
#ifdef _DEBUG
	if( systemOpenResult != NO_ERR)
	{
		char Buffer[256];
		gos_GetCurrentPath( Buffer, 256 );
		STOP(( "Cannot find \"system.cfg\" file in %s",Buffer ));
	}
#endif

	{
#ifdef _DEBUG
		long systemBlockResult = 
#endif
			systemFile->seekBlock("systemHeap");
		gosASSERT(systemBlockResult == NO_ERR);
		{
			long result = systemFile->readIdULong("systemHeapSize",systemHeapSize);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdULong("guiHeapSize",guiHeapSize);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdULong("logisticsHeapSize",logisticsHeapSize);
			gosASSERT(result == NO_ERR);
		}

#ifdef _DEBUG
		long systemPathResult = 
#endif
			systemFile->seekBlock("systemPaths");
		gosASSERT(systemPathResult == NO_ERR);
		{
			long result = systemFile->readIdString("terrainPath",terrainPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("artPath",artPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("fontPath",fontPath,79);
			gosASSERT(result == NO_ERR);


                // sebi: get user dependent savegame directory
                char userDataDir[1024] = {0};
                if(!gos_GetUserDataDirectory(userDataDir, sizeof(userDataDir))) {
			    SPEW(("PATHS", "Failed to get user data directory"));
                    gos_TerminateApplication();
                }
    
                S_snprintf(savePath, sizeof(savePath), "%s" PATH_SEPARATOR "%s" PATH_SEPARATOR, userDataDir, "savegame" );

                SPEW(("SAVELOAD", savePath));


			result = systemFile->readIdString("spritePath",spritePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("shapesPath",shapesPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("soundPath",soundPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("objectPath",objectPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("cameraPath",cameraPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("tilePath",tilePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("missionPath",missionPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("warriorPath",warriorPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("profilePath",profilePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("interfacepath",interfacePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("moviepath",moviePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("CDsoundPath",CDsoundPath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("CDmoviepath",CDmoviePath,79);
			gosASSERT(result == NO_ERR);

			result = systemFile->readIdString("CDspritePath",CDspritePath,79);
			gosASSERT(result == NO_ERR);
		}

#ifdef _DEBUG
		long fastFileResult = 
#endif
			systemFile->seekBlock("FastFiles");
		gosASSERT(fastFileResult == NO_ERR);
		{
			long result = systemFile->readIdLong("NumFastFiles",maxFastFiles);
			if (result != NO_ERR)
				maxFastFiles = 0;

			if (maxFastFiles)
			{
				fastFiles = (FastFile **)malloc(maxFastFiles*sizeof(FastFile *));
				memset(fastFiles,0,maxFastFiles*sizeof(FastFile *));

				int fileNum = 0;
				char fastFileId[64];
				char fileName[100];
				sprintf(fastFileId,"File%d",fileNum);
	
				while (systemFile->readIdString(fastFileId,fileName,99) == NO_ERR)
				{
					bool result = FastFileInit(fileName);
					if (!result)
						STOP(("Unable to startup fastfiles.  Probably an old one in the directory!!"));

					fileNum++;
					snprintf(fastFileId, sizeof(fastFileId),"File%d",fileNum);
				}
			}
		}
		
		long result = systemFile->seekBlock("UseMusic");
		if (result == NO_ERR)
			useMusic = TRUE;
		else
			useMusic = FALSE;
			
		result = systemFile->seekBlock("UseSound");
		if (result == NO_ERR)
		{
			useSound = TRUE;
		}
		else
		{
			useSound = FALSE;
			useMusic = FALSE;
		}

		result = systemFile->seekBlock("CameraSettings");
		if (result == NO_ERR)
		{
			result = systemFile->readIdFloat("MaxPerspective",Camera::MAX_PERSPECTIVE);
			if (result != NO_ERR)
				Camera::MAX_PERSPECTIVE = 88.0f;

			if (Camera::MAX_PERSPECTIVE > 90.0f)
				Camera::MAX_PERSPECTIVE = 90.0f;

			result = systemFile->readIdFloat("MinPerspective",Camera::MIN_PERSPECTIVE);
			if (result != NO_ERR)
				Camera::MIN_PERSPECTIVE = 18.0f;

			if (Camera::MIN_PERSPECTIVE < 0.0f)
				Camera::MIN_PERSPECTIVE = 0.0f;

			result = systemFile->readIdFloat("MaxOrtho",Camera::MAX_ORTHO);
			if (result != NO_ERR)
				Camera::MAX_ORTHO = 88.0f;

			if (Camera::MAX_ORTHO > 90.0f)
				Camera::MAX_ORTHO = 90.0f;

			result = systemFile->readIdFloat("MinOrtho",Camera::MIN_ORTHO);
			if (result != NO_ERR)
				Camera::MIN_ORTHO = 18.0f;

			if (Camera::MIN_ORTHO < 0.0f)
				Camera::MIN_ORTHO = 0.0f;

			result = systemFile->readIdFloat("AltitudeMinimum",Camera::AltitudeMinimum);
			if (result != NO_ERR)
				Camera::AltitudeMinimum = 560.0f;

			if (Camera::AltitudeMinimum < 110.0f)
				Camera::AltitudeMinimum = 110.0f;

			result = systemFile->readIdFloat("AltitudeMaximumHi",Camera::AltitudeMaximumHi);
			if (result != NO_ERR)
				Camera::AltitudeMaximumHi = 1600.0f;

			result = systemFile->readIdFloat("AltitudeMaximumLo",Camera::AltitudeMaximumLo);
			if (result != NO_ERR)
				Camera::AltitudeMaximumLo = 1500.0f;
		}
	}

	systemFile->close();
	delete systemFile;
	systemFile = NULL;


	//--------------------------------------------------------------
	// Read in Prefs.cfg
	bool fullScreen = false;
	FitIniFilePtr prefsFile = new FitIniFile;
	FitIniFilePtr optsFile = new FitIniFile;

	long prefsOpenResult = prefsFile->open("prefs.cfg");

	gosASSERT (prefsOpenResult == NO_ERR);
	
	prefsOpenResult = optsFile->open(gOptionsCfgPath);
	
	gosASSERT (prefsOpenResult == NO_ERR);
	
	{
#ifdef _DEBUG
		long prefsBlockResult = 
#endif
			prefsFile->seekBlock("MechCommander2");
			optsFile->seekBlock("MechCommander2");
		gosASSERT(prefsBlockResult == NO_ERR);
		{
			/*The following commented out options have been moved to "options.cfg" and are
			handled by the CPrefs class (in "prefs.h"). They have been moved to CPrefs
			because these options are potentially affected by the options screen and may
			need to support "apply, cancel and save" functionality.
			
			Understood.  Game must also know about them know or it cannot start up correctly!!
			-fs
			*/
			
			// store volume settings in global variable since soundsystem 
			// does not exist yet.  These will be set in SoundSystem::init()
			long result = optsFile->readIdLong("DigitalMasterVolume",DigitalMasterVolume);
			if (result != NO_ERR)
				DigitalMasterVolume = 255;

			result = optsFile->readIdLong("MusicVolume",MusicVolume);
			if (result != NO_ERR)
				MusicVolume = 64;

			result = optsFile->readIdLong("RadioVolume",RadioVolume);
			if (result != NO_ERR)
				RadioVolume = 64;

			result = optsFile->readIdLong("SFXVolume",sfxVolume);
			if (result != NO_ERR)
				sfxVolume = 64;

			result = optsFile->readIdLong("BettyVolume",BettyVolume);
			if (result != NO_ERR)
				BettyVolume = 64;

			result = optsFile->readIdBoolean( "Shadows", useShadows);
			if (result != NO_ERR)
				useShadows = true;

			result = optsFile->readIdBoolean( "DetailTexture", useWaterInterestTexture);
			if (result != NO_ERR)
				useWaterInterestTexture = true;

			result = optsFile->readIdLong("Difficulty",GameDifficulty);
			if (result != NO_ERR)
				GameDifficulty = 1;
				
			result = optsFile->readIdBoolean("UnlimitedAmmo",useUnlimitedAmmo);
			if (result != NO_ERR)
				useUnlimitedAmmo = true;

			result = optsFile->readIdLong("Rasterizer",renderer);
			if (result != NO_ERR)
				renderer = 0;

			if ((renderer < 0) || (renderer > 3))
				renderer = 0;

                
			result = optsFile->readIdLong("ResolutionX",resolutionX);
			if (result != NO_ERR)
				resolutionX = 800;
                
			result = optsFile->readIdLong("ResolutionY",resolutionY);
			if (result != NO_ERR)
				resolutionY = 600;

			result = optsFile->readIdBoolean("FullScreen",fullScreen);
			if (result != NO_ERR)
				fullScreen = true;

			result = optsFile->readIdLong("Brightness",gammaLevel);
			if (result != NO_ERR)
				gammaLevel = 0;

			result = optsFile->readIdBoolean( "useLeftRightMouseProfile", useLeftRightMouseProfile );
			if ( result != NO_ERR )
				useLeftRightMouseProfile = true;

			bool asyncMouse = false;
			result = optsFile->readIdBoolean( "useAsyncMouse", asyncMouse );
			if ( result != NO_ERR )
				asyncMouse = false;

			mc2UseAsyncMouse = asyncMouse;

			long filterSetting = 0;
			result = prefsFile->readIdLong("FilterState",filterSetting);
			if (result == NO_ERR)
			{
				switch (filterSetting)
				{
				default:
					case 0:
						FilterState = gos_FilterNone;
					break;

					case 1:
						FilterState = gos_FilterBiLinear;
					break;

					case 2:
						FilterState = gos_FilterTriLinear;
					break;
				}
			}

                long tmp = 0;
			result = prefsFile->readIdLong("TerrainTextureRes", tmp);
			if (result != NO_ERR)
				TERRAIN_TXM_SIZE = 64;
                else {
                    TERRAIN_TXM_SIZE = (int)tmp;
                }

			result = prefsFile->readIdLong("ObjectTextureRes", tmp);
			if (result != NO_ERR)
				ObjectTextureSize = 128;
                else {
                    ObjectTextureSize = tmp;
                }

			result = prefsFile->readIdFloat("DoubleClickThreshold",doubleClickThreshold);
			if (result != NO_ERR)
				doubleClickThreshold = 0.2f;

                // sebi??
			//result = prefsFile->readIdLong("DragThreshold",dragThreshold);
			result = prefsFile->readIdFloat("DragThreshold",dragThreshold);
			if (result != NO_ERR)
				dragThreshold = .01667f;
				
			result = prefsFile->readIdULong("BaseVertexColor",BaseVertexColor);
			if (result != NO_ERR)
				BaseVertexColor = 0x00000000;
				
			result = prefsFile->readIdBoolean("RealLOS",useRealLOS);
			if (result != NO_ERR)
				useRealLOS = true;
				
			result = prefsFile->readIdLong("GameVisibleVertices",GameVisibleVertices);
			if (result != NO_ERR)
				GameVisibleVertices = 30;
				
			result = prefsFile->readIdFloat("MaxClipDistance",Camera::MaxClipDistance);
			if (result != NO_ERR)
				Camera::MaxClipDistance	= 3000.0f;
				
			result = prefsFile->readIdFloat("MinHazeDistance",Camera::MinHazeDistance);
			if (result != NO_ERR)
				Camera::MinHazeDistance	= 2000.0f;
				
			result = prefsFile->readIdFloat("View0Zoom",Camera::cameraZoom[0]);
			if (result != NO_ERR)
				Camera::cameraZoom[0] = 1200.0f;
				
			result = prefsFile->readIdFloat("View0Tilt",Camera::cameraTilt[0]);
			if (result != NO_ERR)
				Camera::cameraTilt[0] = 35.0f;
				
			result = prefsFile->readIdFloat("View1Zoom",Camera::cameraZoom[1]);
			if (result != NO_ERR)
				Camera::cameraZoom[1] = 1200.0f;
				
			result = prefsFile->readIdFloat("View1Tilt",Camera::cameraTilt[1]);
			if (result != NO_ERR)
				Camera::cameraTilt[1] = 35.0f;
				
			result = prefsFile->readIdFloat("View2Zoom",Camera::cameraZoom[2]);
			if (result != NO_ERR)
				Camera::cameraZoom[2] = 1200.0f;
				
			result = prefsFile->readIdFloat("View2Tilt",Camera::cameraTilt[2]);
			if (result != NO_ERR)
				Camera::cameraTilt[2] = 35.0f;
				
			result = prefsFile->readIdFloat("View3Zoom",Camera::cameraZoom[3]);
			if (result != NO_ERR)
				Camera::cameraZoom[3] = 1200.0f;
				
			result = prefsFile->readIdFloat("View3Tilt",Camera::cameraTilt[3]);
			if (result != NO_ERR)
				Camera::cameraTilt[3] = 35.0f;
		}
	}
	
	prefsFile->close();
	optsFile->close();
	
	delete prefsFile;
	prefsFile = NULL;
	
	delete optsFile;
	optsFile = NULL;
	
	//---------------------------------------------------------------------
	//void __stdcall gos_SetScreenMode( DWORD Width, DWORD Height, DWORD bitDepth=16, DWORD Device=0, bool disableZBuffer=0, bool AntiAlias=0, bool RenderToVram=0, bool GotoFullScreen=0, int DirtyRectangle=0, bool GotoWindowMode=0, bool EnableStencil=0, DWORD Renderer=0 );

	/*The following commented out code is now handled by CPrefs::applyPrefs()
	(in "prefs.cpp").*/

	/* load and apply options from "options.cfg" */
	prefs.load();
	prefs.applyPrefs();


	//--------------------------------------------------
	// Setup Mouse Parameters from Prefs.CFG
	userInput = new UserInput;
	userInput->init();
	userInput->setMouseDoubleClickThreshold(doubleClickThreshold);
	userInput->setMouseDragThreshold(dragThreshold);
	//--------------------------------------------------

	
	char temp[256];
	cLoadString( IDS_FLOAT_HELP_FONT, temp, 255 );
	char* pStr = strstr( temp, "," );
	if ( pStr )
	{
		gosFontScale = -atoi( pStr + 1 );
		*pStr = 0;
	}
	char path [256];
	strcpy( path, "assets" PATH_SEPARATOR "graphics" PATH_SEPARATOR );
	strcat( path, temp );	

	gosFontHandle = gos_LoadFont(path);
	FontHandle = gosFontHandle;

	globalFloatHelp = new FloatHelp(MAX_FLOAT_HELPS);

	//
	//----------------------------------
	// Start associated stuff.
	//----------------------------------
	
	//-------------------------------
	// Used to output debug stuff!
	// Mondo COOL!
	// simply do this in the code and stuff goes to the file called mc2.output
	//		DEBUG_STREAM << thing_you_want_to_output
	//
	// IMPORTANT NOTE:
	Stuff::InitializeClasses();
	MidLevelRenderer::InitializeClasses(8192*4,8192,0,0,true);
	gosFX::InitializeClasses();
	
	gos_PushCurrentHeap(MidLevelRenderer::Heap);

	MidLevelRenderer::TGAFilePool *pool = new MidLevelRenderer::TGAFilePool("data" PATH_SEPARATOR "tgl" PATH_SEPARATOR "128" PATH_SEPARATOR);
	MidLevelRenderer::MLRTexturePool::Instance = new MidLevelRenderer::MLRTexturePool(pool);

	MidLevelRenderer::MLRSortByOrder *cameraSorter = new MidLevelRenderer::MLRSortByOrder(MidLevelRenderer::MLRTexturePool::Instance);
	theClipper = new MidLevelRenderer::MLRClipper(0, cameraSorter);
	
	gos_PopCurrentHeap();

	//------------------------------------------------------
	// Start the GOS FX.
	gos_PushCurrentHeap(gosFX::Heap);
	
	loadEffectLibrary();
	
	gosFX::LightManager::Instance = new gosFX::LightManager();

	gos_PopCurrentHeap();


	//--------------------------------------------------------------
	// Start the GUI Heap.
	guiHeap = new UserHeap;
	gosASSERT(guiHeap != NULL);
	
	guiHeap->init(guiHeapSize,"GUI");
	
	//------------------------------------------------
	// Fire up the MC Texture Manager.
	mcTextureManager = new MC_TextureManager;
	mcTextureManager->start();

	//--------------------------------------------------------------
	// Load up the mouse cursors
	userInput->initMouseCursors("cursors");
	userInput->mouseOff();
	userInput->setMouseCursor(mState_NORMAL);

	//------------------------------------------------
	// Give the Sound System a Whirl!
	soundSystem = new GameSoundSystem;
	soundSystem->init();
	((SoundSystem *)soundSystem)->init("sound");
	sndSystem = soundSystem; // for things in the lib that use sound
	
	//-----------------------------------------------
	// Only used by camera to retrieve screen coords.
	globalPane = new PANE;
	globalWindow = new WINDOW;

	globalPane->window = globalWindow;
	globalPane->x0 = 0;
	globalPane->y0 = 0;
	globalPane->x1 = Environment.screenWidth;
	globalPane->y1 = Environment.screenHeight;

	globalWindow->buffer = NULL;			//This is set at the start of Renders.  For now we HOLD LOCK during entire old 2D render test.  This will go away once we hit 3D
	globalWindow->shadow = NULL;
	globalWindow->stencil = NULL;
	globalWindow->x_max = globalPane->x1 - globalPane->x0 - 1;
	globalWindow->y_max = globalPane->y1 - globalPane->y0 - 1;

	//---------------------------------------------------------
	// Start the Timers
	timerManager = new TimerManager;
	timerManager->init();

	//---------------------------------------------------------
	// Start the Color table code
	initColorTables();
			
	//---------------------------------------------------------
	// Start the Mission, Scenario and Logistics classes here
	mission = new Mission;
	
	logistics = new Logistics;


	StartupNetworking();


	if (justStartMission)
	{
		logistics->setLogisticsState(log_STARTMISSIONFROMCMDLINE);
		char commandersToLoad[MAX_MC_PLAYERS][3] = {{0, 0, 0}, {1, 1, 1}, {2, 0, 2}, {3, 3, 3}, {4, 4, 4}, {5, 5, 5}, {6, 6, 6}, {7, 7, 7}};
		{
			// a mission that is not there: say so and stop (a release build
			// would go on without its file and crash)
			FullPathFileName fitName;
			fitName.init(missionPath, missionName, ".fit");
			FitIniFile fit;
			if (fit.open(fitName) != NO_ERR) {
				fprintf(stderr, "[mission] no mission named '%s' (%s)\n", missionName, (const char*)fitName);
				fflush(stderr);
				exit(2);
			}
			fit.close();
		}
		replay::MissionLoading(missionName);
		mission->init(missionName, MISSION_LOAD_SP_QUICKSTART, 0, NULL, commandersToLoad);
		eye->activate();
		eye->update();
		mission->start();
	}
	else
	{
		int param = log_SPLASH;
		if ( MPlayer && MPlayer->launchedFromLobby )
			param = log_ZONE;
		logistics->start( param);				//Always start with logistics in Splash Screen Mode
		Mission::initBareMinimum();
	}

	initDialogs();

	gos_EnableSetting(gos_Set_LoseFocusBehavior, 2 );

	DWORD numJoysticks = gosJoystick_CountJoysticks();

	for (long i=0;i<numJoysticks;i++)
	{
		gosJoystick_Info joyInfo;
		gosJoystick_GetInfo(i, &joyInfo);
		
		//Search for the Attila Strategic Commander here.
		// Look for the Attila VidPid 0x045e0033 (Unique!)
		// Andy G did not do what I asked for here.  Will do in our version when we branch.
		// For NOW, ANY 3 Axis joystick with 15 buttons is a Strategic Commander.
		if ((joyInfo.nAxes == 3) && (joyInfo.nButtons == 15))
		{
			userInput->addAttila(i);
			gosJoystick_SetPolling(i, true, 0.1f);
		}
	}

	gameStarted = true;

	//Make any directories we need which should be empty.
	CreateDirectory(savePath,NULL);
	CreateDirectory(transcriptsPath,NULL);


}

//---------------------------------------------------------------------------

void __stdcall TerminateGameEngine()
{
	replay::Finish("the game quit");
	if (!gameStarted)
		return;

	//--------------------------------------------------
	// Setup Mouse Parameters from Prefs.CFG
	if (userInput)
	{
		//Must call this to shut off the mouse async draw thread.
		//DO NOT DELETE Yet!!  Too many things assume this is around.
		userInput->destroy();
	}

	//--------------------------------------------------


	ShutdownNetworking();

	delete theClipper;
	theClipper = NULL;

	//---------------------------------------------------------
	// End the Mission, Operation and Logistics classes here
	if (mission)
	{
		mission->destroy(false);
		delete mission;
		mission = NULL;
	}

	if (logistics)
	{
		logistics->destroy();
		delete logistics;
		logistics = NULL;
	}

	endDialogs();

	if (optionsScreenWrapper)
	{
		optionsScreenWrapper->destroy();
		delete optionsScreenWrapper;
		optionsScreenWrapper = NULL;
	}

	//---------------------------------------------------------
	// Start the Color table code
	destroyColorTables();


	//---------------------------------------------------------
	// End the Timers
	delete timerManager;
	timerManager = NULL;

	//---------------------------------------------------------
	// TEST of PORT
	// Create VFX PANE and WINDOW to test draw of old terrain!
	if (globalPane)
	{
		delete globalPane;
		globalPane = NULL;
	}

	if (globalWindow)
	{
		delete globalWindow;
		globalWindow = NULL;
	}

	//-------------------------------------------------------------
	// Shut down the soundSytem for a change!
	if (soundSystem)
	{
		soundSystem->destroy();

		delete soundSystem;
		soundSystem = NULL;
	}

	//------------------------------------------------
	// shutdown the MC Texture Manager.
	if (mcTextureManager)
	{
            // sebi: destroy is called from destructor anyway, and
            // by calling it here before destructor, we a are causing memory leak:
            // lzBuffer1 & lzBuffer2 will not be freed because
            // textureCacheHeap will be NULL

		delete mcTextureManager;
		mcTextureManager = NULL;
	}

	delete globalFloatHelp;
	globalFloatHelp = NULL;

	//--------------------------------------------------------------
	// End the SystemHeap and globalHeapList
	if (systemHeap)
	{
		systemHeap->destroy();

		delete systemHeap;
		systemHeap = NULL;
	}

	if (guiHeap)
	{
		guiHeap->destroy();

		delete guiHeap;
		guiHeap = NULL;
	}

	if (globalHeapList)
	{
		globalHeapList->destroy();

		delete globalHeapList;
		globalHeapList = NULL;
	}

	//----------------------------------------------------
	// Shutdown the MLR and associated stuff libraries
	//----------------------------------------------------
	gos_PushCurrentHeap(gosFX::Heap);

	delete effectStream;
	delete gosFX::LightManager::Instance;

	gos_PopCurrentHeap();

	//
	//-------------------
	// Turn off libraries
	//-------------------
	//
	gosFX::TerminateClasses();
	MidLevelRenderer::TerminateClasses();
	Stuff::TerminateClasses();

	delete userInput;
	userInput = NULL;

	//Redundant.  Something else is shutting this down.
	//GOS sure does think its bad to delete something multiple times though.
	//Even though it simply never is!

	gos_CloseResourceDLL(gosResourceHandle);

	//
	//--------------------------
	// Turn off the fast Files
	//--------------------------
	//
	FastFileFini();

	//
	//Just down any global allocations
	//
	if (g_textureCache_FilenameOfLastLoadedTexture)
	{
		delete g_textureCache_FilenameOfLastLoadedTexture;
		g_textureCache_FilenameOfLastLoadedTexture = NULL;
	}

	if (ForceGroupIcon::jumpJetIcon)
	{
		delete ForceGroupIcon::jumpJetIcon;
		ForceGroupIcon::jumpJetIcon = NULL;
	}

	if (MechIcon::s_MechTextures)
	{
		delete [] MechIcon::s_MechTextures;
		MechIcon::s_MechTextures = NULL;
	}

	if (ForceGroupIcon::s_textureMemory)
	{
		delete [] ForceGroupIcon::s_textureMemory; 
		ForceGroupIcon::s_textureMemory = NULL; 
	}
}

//-------------------------------
// Test TGL Parser.


extern bool useFog;

extern long terrainLineChanged;

float frameNum = 0.0f;


//---------------------------------------------------------------------------
//
// No multi-thread now!
//
void __stdcall DoGameLogic()
{
	if (MPlayer) {
		MPlayer->update();
		if (MPlayer->waitingToStartMission) 
		{
			if (MPlayer->startMission)
			{
//					logistics->setLogisticsState(log_DONE); // can't do this until screen animates out
				soundSystem->playBettySample(BETTY_NEW_CAMPAIGN);
				MPlayer->waitingToStartMission = false;
			}
		}
	}

	FloatHelp::resetAll();

	//-------------------------------------
	// Get me the current frameRate.
	// Convert to frameLength and any other timing stuff.

	//FrameRate can be zero in GameOS for some unknown fu-cocked reason.
	if (frameRate < Stuff::SMALL)
		frameRate = 4.0f;

	frameLength = 1.0 / frameRate;
	if (frameLength > 0.25f)
		frameLength = 0.25f;

	//Calc out the average frame rate so we can decide if we should use the
	// movie Video or Just the Audio Track!
	currentFrameNum++;
	if (currentFrameNum == 30)
		currentFrameNum = 0;

	last30Frames[currentFrameNum] = frameRate;

	averageFrameRate = 0.0f;
	for (long fc=0;fc<30;fc++)
		averageFrameRate += last30Frames[fc];

	averageFrameRate /= 30.0f;


	//-------------------------------------
	// Poll devices for this frame.
	userInput->update();

	//----------------------------------------
	// Update the Sound System for this frame
	soundSystem->update();
	
	//----------------------------------------
	// Update all of the timers
	timerManager->update();

	//-----------------------------------------------------
	// Update Mission and Logistics here.
	if (logistics)
	{
		long result = logistics->update();
		if (result == log_DONE)
		{
			logistics->stop();
		}
	}

	if ((true == bInvokeOptionsScreenFlag)
		|| (userInput->getKeyDown(KEY_O) && userInput->ctrl() && !userInput->alt() && !userInput->shift()))
	{
		bInvokeOptionsScreenFlag = false;
		if ((!optionsScreenWrapper) || (optionsScreenWrapper->isDone()))
		{
			if (!optionsScreenWrapper)
			{
				optionsScreenWrapper = new OptionsScreenWrapper;
				optionsScreenWrapper->init();
			}
			if (mission && mission->missionInterface && !mission->missionInterface->isPaused())
				mission->missionInterface->togglePauseWithoutMenu();
			optionsScreenWrapper->begin();
		}
	}
	else
	if (mission && (!optionsScreenWrapper || optionsScreenWrapper->isDone() ) )
	{
		long result = mission->update();
		if (MPlayer && (result != 9999))
			MPlayer->updateAfterLogic();
		if (result == 9999) {
			mission->destroy();
			//delete mission;
			if (MPlayer && MPlayer->isServer())
				MPlayer->sendEndMission(1);
			quitGame = true;
		}
		else if (result != mis_PLAYING)
		{
			BotApiMissionEnded(result);
			if (result < mis_PLAYER_DRAW)
				soundSystem->playBettySample(BETTY_MISSION_LOST);
			else if (result > mis_PLAYER_DRAW)
				soundSystem->playBettySample(BETTY_MISSION_WON);
			
			//Gotta get rid of the mission textures before Heidi starts her stuff!
			// No RAM otherwise in mc2_18.
			mcTextureManager->flush(true);

			if (MPlayer && aborted) {
				MPlayer->closeSession();
				MPlayer->setMode(MULTIPLAYER_MODE_NONE);
				logistics->start(log_SPLASH);
				}
			else
				logistics->start(log_RESULTS);		//Should be log_RESULTS!!!!!!
			aborted = false;
			if ( !LogisticsData::instance->campaignOver() || MPlayer || LogisticsData::instance->isSingleMission() ) {
				mission->destroy();
				//delete mission;
			}


		}
	}
	if (optionsScreenWrapper && !optionsScreenWrapper->isDone())
	{
		OptionsScreenWrapper::status_type result = optionsScreenWrapper->update();
		if (result == OptionsScreenWrapper::opt_DONE)
		{
			optionsScreenWrapper->end();
			if (mission && mission->missionInterface && mission->missionInterface->isPaused())
				mission->missionInterface->togglePauseWithoutMenu();
		}
	}


	//---------------------------------------------------
	// Update heap instrumentation.


	//---------------------------------------------------------------
	// Somewhere in all of the updates, we have asked to be excused!
	if (quitGame)
	{
		gos_TerminateApplication();
	}

	if (loadInMissionSave && MPlayer)
		loadInMissionSave = false;	// no quick load in multiplayer
	if (loadInMissionSave)
	{
		//sebi:
            //mission->load("data" PATH_SEPARATOR "savegame" PATH_SEPARATOR "testgame.ims");
            char savegame_path[1024];
            S_snprintf(savegame_path, sizeof(savegame_path)/sizeof(savegame_path[0]), "%s" PATH_SEPARATOR "testgame.ims", savePath);
            mission->load(savegame_path);
		loadInMissionSave = false;
	}
}

//----------------------------------------------------------------------------
// Same command line Parser as MechCommander
void ParseCommandLine(const char *command_line)
{
	int i;
	int n_args = 0;
	int index = 0;
	const int MAX_ARGS = 64;
	char *argv[MAX_ARGS];
	
	char tempCommandLine[4096];
	memset(tempCommandLine,0,4096);
	strncpy(tempCommandLine,command_line,4095);

	// skip leading spaces so they do not produce an empty first argument
	while (tempCommandLine[index] == ' ')
		index++;

	while (tempCommandLine[index] != '\0' && n_args < MAX_ARGS)  // until we null out
	{
		argv[n_args] = tempCommandLine + index;
		n_args++;
		while (tempCommandLine[index] != ' ' && tempCommandLine[index] != '\0')
		{
			index++;
		}
		while (tempCommandLine[index] == ' ')
		{
			tempCommandLine[index] = '\0';
			index++;
		}
	}

	i=0;
	while (i<n_args)
	{
		if (S_stricmp(argv[i],"-mission") == 0)
		{
			i++;
			if (i < n_args)
			{
				justStartMission = true;
				if (argv[i][0] == '"')
				{
					// They typed in a quote, keep reading argvs
					// until you find the close quote
					strcpy(missionName,&(argv[i][1]));
					bool scanName = true;
					while (scanName && (i < n_args))
					{
						i++;
						if (i < n_args)
						{
							strcat(missionName," ");
							strcat(missionName,argv[i]);

							if (strstr(argv[i],"\"") != NULL)
							{
								scanName = false;
								missionName[strlen(missionName)-1] = 0;
							}
						}
						else
						{
							//They put a quote on the line with no space.
							//
							scanName = false;
							missionName[strlen(missionName)-1] = 0;
						}
					}
				}
				else
					strcpy(missionName,argv[i]);
			}
		}
		else if (S_stricmp(argv[i],"-genmap") == 0)
		{
			// M4: make a generated map into a folder and quit
			const char* a[4] = {NULL, NULL, NULL, NULL};
			for (int k = 0; k < 4 && i + 1 < n_args; k++)
				a[k] = argv[++i];
			exit(gen::RunGenMapCommand(a[0], a[1], a[2], a[3]));
		}
		else if (replay::ParseArg(n_args, argv, i, missionName, justStartMission)) {
		}
		i++;
	}
}

bool notFirstTime = false;

//---------------------------------------------------------------------------
//
// Setup the GameOS structure -- This tells GameOS what I am using
//
void __stdcall GetGameOSEnvironment(const char* CommandLine )
{
	gen::InstallMapFileProvider();
	ParseCommandLine(CommandLine);

	Environment.applicationName			= "MechCommander2\\1.0"; // MP012001";

	Environment.debugLog				= "";
	Environment.spew					= "";
	Environment.TimeStampSpew			= 0;

	Environment.GetGameInformation		= GetGameInformation;
	Environment.UpdateRenderers			= UpdateRenderers;
	Environment.InitializeGameEngine	= InitializeGameEngine;
	Environment.DoGameLogic				= DoGameLogic;
	BotApiRegister();
	Environment.TerminateGameEngine		= TerminateGameEngine;

	Environment.Renderer				= 0;

	Environment.allowMultipleApps = false;
	Environment.dontClearRegistry = true;

    Environment.checkCDForFiles = true;
	
	if (useSound)
	{
		Environment.soundDisable			= FALSE;
		Environment.soundHiFi				= TRUE;
		Environment.soundChannels			= 20;
	}
	else
	{
		Environment.soundDisable			= TRUE;
		Environment.soundHiFi				= FALSE;
		Environment.soundChannels			= 0;
	}

	//--------------------------
	// Networking information...
	// MechCommander GUID = {09608800-4815-11d2-92D2-0060973CFB2C}
	// or {0x9608800, 0x4815, 0x11d2, {0x92, 0xd2, 0x0, 0x60, 0x97, 0x3c, 0xfb, 0x2c}}
	Environment.NetworkGame = FALSE;
	Environment.NetworkMaxPlayers = MAX_COMMANDERS;
	Environment.NetworkGUID[0] = 0x09;
	Environment.NetworkGUID[1] = 0x60;
	Environment.NetworkGUID[2] = 0x88;
	Environment.NetworkGUID[3] = 0x00;
	Environment.NetworkGUID[4] = 0x48;
	Environment.NetworkGUID[5] = 0x15;
	Environment.NetworkGUID[6] = 0x11;
	Environment.NetworkGUID[7] = 0xd2;
	Environment.NetworkGUID[8] = 0x92;
	Environment.NetworkGUID[9] = 0xd2;
	Environment.NetworkGUID[10] = 0x00;
	Environment.NetworkGUID[11] = 0x60;
	Environment.NetworkGUID[12] = 0x97;
	Environment.NetworkGUID[13] = 0x3c;
	Environment.NetworkGUID[14] = 0xfb;
	Environment.NetworkGUID[15] = 0x2c;
	
	Environment.Key_FullScreen			= 0;
	Environment.Key_SwitchMonitors		= 0;
	Environment.Key_Exit				= 0;
	Environment.screenWidth				= 800;
	Environment.screenHeight			= 600;
	Environment.bitDepth				= 16;
	Environment.fullScreen				= 0;


	Environment.version					= versionStamp;
	Environment.FullScreenDevice		= 0;
	Environment.AntiAlias				= 0;
	Environment.disableZBuffer			= 0;

//
// Texture infomation
//
	Environment.Texture_S_256			= 6;
	Environment.Texture_S_128			= 1;
	Environment.Texture_S_64			= 0;
	Environment.Texture_S_32			= 1;
	Environment.Texture_S_16			= 5;

	Environment.Texture_K_256			= 2;
	Environment.Texture_K_128			= 5;
	Environment.Texture_K_64			= 5;
	Environment.Texture_K_32			= 5;
	Environment.Texture_K_16			= 5;

	Environment.Texture_A_256			= 0;
	Environment.Texture_A_128			= 1;
	Environment.Texture_A_64			= 5;
	Environment.Texture_A_32			= 1;
	Environment.Texture_A_16			= 0;

	Environment.RaidDataSource			= "MechCommander 2:Raid4"; 
	Environment.RaidFilePath			= "\\\\aas1\\MC2\\Test\\GOSRaid";
	Environment.RaidCustomFields		= "Area=GOSRaid"; 	

	Environment.DisableLowEndCard		= 1;

	Environment.Suppress3DFullScreenWarning = 1;

	Environment.RenderToVram			= 1;

	notFirstTime = true;
}

//***************************************************************************
