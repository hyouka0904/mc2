#define OPTIONSAREA_CPP
/*************************************************************************************************\
OptionsArea.cpp			: Implementation of the OptionsArea component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include"optionsarea.h"
#include "gos_language.h"
#include"prefs.h"
#include"inifile.h"
#include"userinput.h"
#include "../res/resource.h"
#include"prefs.h"
#include"missiongui.h"
#include"logisticsdialog.h"
#include"gamesound.h"
#include"loadscreen.h"

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

CPrefs prefs;
CPrefs originalSettings;

#include"mission.h"
#include "update/gos_update.h"
#include "utils/report_bundle.h"
#include "mc2_version.h"
#include "gos_mods.h"
#include <algorithm>

extern SoundSystem *sndSystem;

#define MSB_TAB0 200
#define MSB_TAB1 201
#define MSB_TAB2 202
#define MSB_TAB3 203
#define MSB_TAB4 204 // Mods (made in code)

#define MSG_NEAR 101
#define MSG_FAR	102
#define MSG_TAB	312

#define MSG_TERRAIN_DETAIL	301
#define MSG_PILOT_VIDS	302
#define MSG_OBJECT_DETAIL	303
#define MSG_SHADOWS		304
#define MSG_NON_WEAPON	305
#define MSG_LOCAL_SHADOWS	306
#define MSG_ASYNC_MOUSE		307
#define MSG_HARDWARE_RASTERIZER 308
#define MSG_RESET	309

#define MSG_GREEN	400
#define MSG_REGULAR	401
#define MSG_VETERAN	402
#define MSG_ELITE	403

#define MSG_BASE	404
#define MSG_ACCENT	405

#define MSG_UNLIMITED_AMMO	406
#define MSG_LEFT_CLICK		407
#define MSG_TEST_VERSIONS	408
#define MSG_SAVE_TRANSCRIPT	408
#define MSG_TUTORIALS		409

#define CTRL	0x10000000
#define SHIFT	0x01000000
#define ALT		0x00100000
#define WAYPT	0x20000000

HotKeyListItem*		HotKeyListItem::s_item = NULL;


OptionsXScreen::OptionsXScreen()
{
	statics = 0;
	rects = 0;
	staticCount = rectCount = buttonCount = textCount = 0;
	buttons = 0;
	textObjects = 0;
	bDone = 0;
	curTab = 0;
	helpTextArrayID = 1;
}

OptionsXScreen::~OptionsXScreen()
{
	for ( int i = 0; i < 5; i++ )
		delete tabAreas[i];
}

void OptionsXScreen::selectTab( int tab )
{
	for ( int i = MSB_TAB0; i < MSB_TAB3+1; i++ )
		getButton( i )->press( 0 );
	modsTab.press( 0 );
	if ( tab == 4 )
		modsTab.press( true );
	else
		getButton( MSB_TAB0 + tab )->press( true );
	curTab = tab;
}


int OptionsXScreen::indexOfButtonWithID(int id)
{
	int i;
	for (i = 0; i < buttonCount; i++)
	{
		if (buttons[i].getID() == id)
		{
			return i;
		}
	}
	return -1;
}

void OptionsXScreen::init(FitIniFile* file)
{

	LogisticsScreen::init( *file, "Static", "Text", "Rect", "Button", "Edit" );	

	const char* fileNames[4] = 
	{
		"mcl_optionsgraphics",
		"mcl_optionsaudio",
		"mcl_optionsgameplay",
		"mcl_optionshotkeys"
	};

	OptionsGraphics* pGraphics = new OptionsGraphics;
	tabAreas[0] = pGraphics;
	OptionsAudio* pAudio = new OptionsAudio;
	tabAreas[1] = pAudio;
	OptionsGamePlay* pPlay = new OptionsGamePlay;
	tabAreas[2] = pPlay;
	OptionsHotKeys* pKeys = new OptionsHotKeys;
	tabAreas[3] = pKeys;
	OptionsMods* pMods = new OptionsMods;
	tabAreas[4] = pMods;

	FullPathFileName path;
	for ( int i = 0; i < 4;i++ )
	{
		path.init( artPath, fileNames[i], ".fit" );
		FitIniFile tmpFile;
		if ( NO_ERR != tmpFile.open( path ) )
		{
			char error[256];
			sprintf( error, "couldn't open file %s", (const char*)path );
			Assert( 0, 0, error );
			return;	
		}

		tabAreas[i]->init( tmpFile, "Static", "Text", "Rect", "Button", "Edit" );
		tabAreas[i]->moveTo( rects[2].x(), rects[2].y() );

	}

	// 640: offset x = -80, y = -90
	// 800: offset none
	// 1024: offset x = 113, y = 54
	// 1280: offset x = 240, y = 182
	// 1600: offset x = 400, y = 270

	long xOffset = 0;
	long yOffset = 0;

	switch (Environment.screenWidth)
	{
	case 640:
		xOffset = -80;
		yOffset = -90;
		break;

	case 1024:
		xOffset = 13;
		yOffset = 54;
		break;
	
	case 1280:
		xOffset = 240;
		yOffset = 182;
		break;
	
	case 1600:
		xOffset = 400;
		yOffset = 270;
		break;



	}

	move( xOffset, yOffset );


	pGraphics->init(xOffset, yOffset);
	pAudio->init(xOffset, yOffset);
	pPlay->init(xOffset, yOffset);
	pKeys->init(xOffset, yOffset);

	// Five tabs where the layout has four: the same row, narrower buttons
	{
		aButton* first = getButton( MSB_TAB0 );
		aButton* last = getButton( MSB_TAB3 );
		aAnimButton* proto = dynamic_cast<aAnimButton*>( last );
		if ( proto )
		{
			modsTab = *proto;
			modsTab.setID( MSB_TAB4 );
			modsTab.setText( IDS_OPTIONS_TAB_MODS );
			modsTab.setHelpID( 0 );
			const long left = (long)first->globalX(), right = (long)last->globalRight();
			const long gap = 8, w = ( right - left - 4 * gap ) / 5;
			aButton* tabs[5] = { getButton( MSB_TAB0 ), getButton( MSB_TAB1 ), getButton( MSB_TAB2 ),
								 getButton( MSB_TAB3 ), &modsTab };
			for ( int i = 0; i < 5; i++ )
			{
				tabs[i]->setWidth( w );
				tabs[i]->move( (float)( left + i * ( w + gap ) - (long)tabs[i]->globalX() ), 0.f );
			}
		}
		GUI_RECT area = { (long)rects[2].globalX(), (long)rects[2].globalY(),
						  (long)rects[2].globalRight(), (long)rects[2].globalBottom() };
		pMods->init( area );
	}

	//Needs to be 8.3 or it won't go on the CD!!
	originalSettings.load( gOrgPrefsCfgPath );

	prefs.load();


	for (int i = 0; i < 5; i++ )
		tabAreas[i]->begin();

	if ( mission && strlen( mission->getMissionFileName() ) )
	{
		getButton( MSB_TAB2 )->disable( true );
		modsTab.disable( true ); // a restart would end the mission
	}

	for (int i = 0; i < buttonCount; i++ )
	{
		if ( MSB_TAB0 > buttons[i].getID() || MSB_TAB3 < buttons[i].getID() )
			buttons[i].setMessageOnRelease( );
	}

	selectTab( 0 );

	bShowWarning = false;
	bOfferRestart = false;
	bModsLeaveDialog = false;
	bModsApplyDialog = false;
	bModsWarning = false;
}

void OptionsXScreen::render()
{
	GUI_RECT rect = { 0, 0, Environment.screenWidth, Environment.screenHeight };
	drawRect( rect, 0xff000000 );
	rects[1].setColor( 0xff000000 );
	rects[1].render();
	if ( curTab < 2 )
		tabAreas[curTab]->render();
	rects[1].setColor( 0 );
	LogisticsScreen::render();


	modsTab.render();
	if ( curTab == 4 )
		modsTab.render();
	else
		getButton( MSB_TAB0 + curTab )->render();

	if ( curTab >= 2 )
		tabAreas[curTab]->render();

    if (bOfferRestart || bModsLeaveDialog || bModsApplyDialog)
        LogisticsOKDialog::instance()->render();
    else if ( bShowWarning || bModsWarning )
    {
        LogisticsOneButtonDialog::instance()->render();
	}
}

// Writes each setting the player changed to the log, so a bug report shows it
static void logPrefChanges( const CPrefs& a, const CPrefs& b )
{
	int n = 0;
#define LOG_PREF( field ) \
	if ( a.field != b.field ) \
	{ \
		fprintf( stderr, "options: %s %ld -> %ld\n", #field, (long)a.field, (long)b.field ); \
		n++; \
	}
	// The colour swatches add an opaque alpha byte to the stored colour
#define LOG_COLOR( field ) \
	if ( (a.field & 0xffffff) != (b.field & 0xffffff) ) \
	{ \
		fprintf( stderr, "options: %s %06lx -> %06lx\n", #field, a.field & 0xffffffL, b.field & 0xffffffL ); \
		n++; \
	}
	LOG_PREF( DigitalMasterVolume ) LOG_PREF( MusicVolume ) LOG_PREF( sfxVolume )
	LOG_PREF( RadioVolume ) LOG_PREF( BettyVolume )
	LOG_PREF( useShadows ) LOG_PREF( useWaterInterestTexture ) LOG_PREF( useHighObjectDetail )
	LOG_PREF( GameDifficulty ) LOG_PREF( useUnlimitedAmmo ) LOG_PREF( renderer )
	LOG_PREF( resolutionX ) LOG_PREF( resolutionY ) LOG_PREF( fullScreen ) LOG_PREF( gammaLevel )
	LOG_PREF( useLeftRightMouseProfile ) LOG_COLOR( baseColor ) LOG_COLOR( highlightColor )
	LOG_PREF( faction ) LOG_PREF( pilotVideos ) LOG_PREF( useNonWeaponEffects )
	LOG_PREF( useLocalShadows ) LOG_PREF( asyncMouse ) LOG_PREF( fogPos ) LOG_PREF( bitDepth )
	LOG_PREF( saveTranscripts ) LOG_PREF( tutorials )
	LOG_PREF( useGamepad ) LOG_PREF( gamepadCursorSpeed )
#undef LOG_PREF
#undef LOG_COLOR
	fprintf( stderr, "options: saved (%d setting%s changed)\n", n, n == 1 ? "" : "s" );
}

// Accept without its warnings: the settings of every tab, and the language
void OptionsXScreen::saveSettings()
{
	auto* gameplay = static_cast<OptionsGamePlay*>(tabAreas[2]);
	const CPrefs before = prefs;
	for ( int i = 0; i < 5; i++ )
		tabAreas[i]->end();
	logPrefChanges( before, prefs );
	prefs.save();
	if ( gameplay->languagePreferenceChanged() )
		savePreferredLanguage( gameplay->selectedLanguage() );
}

int	OptionsXScreen::handleMessage( unsigned long message, unsigned long who)
{
	if ( aMSG_LEFTMOUSEDOWN != message )
		return 0;

	switch ( who )
	{
	case MSB_TAB0:
	case MSB_TAB1:
	case MSB_TAB2:
	case MSB_TAB3:
	case MSB_TAB4:
		selectTab( who - MSB_TAB0 );
		return 0;

	case YES:
	case NO:
		if ( static_cast<OptionsMods*>(tabAreas[4])->dirty() )
		{
			// leaving with mod changes that were not applied
			fprintf( stderr, "[mods] unapplied changes: asking before leaving\n" );
			auto* dialog = LogisticsOKDialog::instance();
			dialog->setText( IDS_MODS_UNSAVED, IDS_MODS_GO_BACK, IDS_MODS_DISCARD );
			dialog->begin();
			bModsLeaveDialog = true;
			modsLeaveAction = who;
			return 1;
		}
		break;

	default:
		return 0;
	}

	if ( who == NO )
	{
		fprintf( stderr, "options: cancelled\n" );
		(dynamic_cast<OptionsGamePlay *>(tabAreas[2]))->resetCamera();
		prefs.load();
		prefs.applyPrefs(0);
		bDone = true;
		return 1;
	}

	int oldResX = prefs.resolutionX;
	int oldResY = prefs.resolutionY;
	int oldDepth = prefs.bitDepth;
	auto* gameplay = static_cast<OptionsGamePlay*>(tabAreas[2]);
	const CPrefs before = prefs;
	for ( int i = 0; i < 5; i++ )
		tabAreas[i]->end();
	logPrefChanges( before, prefs );

	prefs.save();
	prefs.applyPrefs(0);
	LoadScreenWrapper::changeRes();

	int newResX = prefs.resolutionX;
	int newResY = prefs.resolutionY;
	int newDepth = prefs.bitDepth;

	const bool resolutionChanged = newResX != oldResX || newResY != oldResY || newDepth != oldDepth;
	const bool languageChanged = gameplay->languagePreferenceChanged();
	const bool languageSaved = !languageChanged || savePreferredLanguage(gameplay->selectedLanguage());
	if ( languageChanged )
		fprintf( stderr, "options: language -> %s%s\n", gameplay->selectedLanguage().c_str(),
				 languageSaved ? "" : " (could not be saved)" );
	const bool restartRequired = languageChanged && languageSaved &&
		gameplay->selectedLanguage() != gos_LanguageCode();
	if ( resolutionChanged || restartRequired || !languageSaved )
	{
		int warning = IDS_SWAP_RESOLUTION_WARNING;
		if ( !languageSaved )
			warning = IDS_LANGUAGE_SAVE_FAILED;
		else if ( restartRequired )
			warning = resolutionChanged ? IDS_LANGUAGE_AND_RESOLUTION_WARNING : IDS_LANGUAGE_RESTART_WARNING;
		if (restartRequired)
		{
			auto* dialog = LogisticsOKDialog::instance();
			dialog->setText(warning, IDS_LANGUAGE_RESTART_LATER, IDS_LANGUAGE_RESTART_NOW);
			dialog->begin();
			bOfferRestart = true;
		}
		else
		{
			auto* dialog = LogisticsOneButtonDialog::instance();
			dialog->setText(warning, IDS_DIALOG_OK, IDS_DIALOG_OK);
			dialog->begin();
			bShowWarning = true;
		}
	}
	else
		bDone = true;

	return 1;
}

bool OptionsXScreen::isDone()
{
	return bDone;
}

void OptionsXScreen::update()
{
    if (bOfferRestart)
    {
        auto* dialog = LogisticsOKDialog::instance();
        dialog->update();
        if (dialog->isDone())
        {
            const bool restart = dialog->getStatus() == YES;
            dialog->end();
            bOfferRestart = false;
            if (restart && gos_update::queueGameRestart())
                gos_TerminateApplication();
            bDone = true;
        }
        return;
    }

	if ( bModsLeaveDialog )
	{
		auto* dialog = LogisticsOKDialog::instance();
		dialog->update();
		if ( dialog->isDone() )
		{
			const bool discard = dialog->getStatus() == YES;
			dialog->end();
			bModsLeaveDialog = false;
			auto* mods = static_cast<OptionsMods*>(tabAreas[4]);
			if ( discard )
			{
				fprintf( stderr, "[mods] changes discarded\n" );
				mods->discard();
				handleMessage( aMSG_LEFTMOUSEDOWN, modsLeaveAction );
			}
			else
			{
				fprintf( stderr, "[mods] back to the mods (pending: %s)\n", mods->pendingText().c_str() );
				selectTab( 4 );
			}
		}
		return;
	}

	if ( bModsApplyDialog )
	{
		auto* dialog = LogisticsOKDialog::instance();
		dialog->update();
		if ( dialog->isDone() )
		{
			const bool restart = dialog->getStatus() == YES;
			dialog->end();
			bModsApplyDialog = false;
			auto* mods = static_cast<OptionsMods*>(tabAreas[4]);
			if ( !restart )
				fprintf( stderr, "[mods] apply: not now (pending: %s)\n", mods->pendingText().c_str() );
			else if ( mods->save() )
			{
				// the other tabs are kept as Accept would keep them
				saveSettings();
				if ( gos_update::queueGameRestart() )
					gos_TerminateApplication();
				bDone = true;
			}
			else
			{
				bModsWarning = true;
				auto* warning = LogisticsOneButtonDialog::instance();
				warning->setText( IDS_MODS_SAVE_FAILED, IDS_DIALOG_OK, IDS_DIALOG_OK );
				warning->begin();
			}
		}
		return;
	}

	if ( bModsWarning )
	{
		LogisticsOneButtonDialog::instance()->update();
		if ( LogisticsOneButtonDialog::instance()->isDone() )
		{
			LogisticsOneButtonDialog::instance()->end();
			bModsWarning = false;
		}
		return;
	}

	if ( bShowWarning )
	{
		LogisticsOneButtonDialog::instance()->update();
		if ( LogisticsOneButtonDialog::instance()->isDone() )
			bDone = true;

		return;
	}

	LogisticsScreen::update();
	// the copied button has no parent to tell: it only presses itself
	modsTab.update();
	if ( modsTab.isPressed() && curTab != 4 )
		selectTab( 4 );
	tabAreas[curTab]->update();

	auto* mods = static_cast<OptionsMods*>(tabAreas[4]);
	if ( curTab == 4 && mods->applyRequested() )
	{
		fprintf( stderr, "[mods] apply: asking to restart (pending: %s)\n", mods->pendingText().c_str() );
		auto* dialog = LogisticsOKDialog::instance();
		dialog->setText( IDS_MODS_RESTART_CONFIRM, IDS_DIALOG_NO, IDS_DIALOG_YES );
		dialog->begin();
		bModsApplyDialog = true;
	}
	


}

void OptionsXScreen::updateOptions()
{
}


//////////////////////////////////////////////
/*
ResModes resModes[10] = {
	 640, 480, 16,
	 640, 480, 32, 
	 800, 600, 16, 
	 800, 600, 32, 
	1024, 768, 16, 
	1024, 768, 32, 
	1280,1024, 16, 
	1280,1024, 32, 
	1600,1200, 16, 
	1600,1200, 32
};

bool availableMode[10] = {
	true,true,true,true,true,
	true,true,true,true,true
};
*/


OptionsGraphics::OptionsGraphics()
{
    resolutionModes = NULL;
    resolutionModesStr = NULL;
    numResolutionModes = 0;
}

int OptionsGraphics::findResolution( int xRes, int yRes ) const
{
    for ( int i = 0; i < numResolutionModes; i++ )
        if ( resolutionModes[i].xRes == xRes && resolutionModes[i].yRes == yRes )
            return i;
    return -1;
}

void OptionsGraphics::init(long xOffset, long yOffset)
{
	FullPathFileName path;
	path.init( artPath, "mcl_options_combobox0", ".fit" );
	FitIniFile file;
	if ( NO_ERR !=file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;	
	}

	getButton( MSG_RESET )->setMessageOnRelease();
	reportFont.init( IDS_CHAT_FONT );

	resolutionList.init( &file, "PlayerNameComboBox" );
	resolutionList.move( globalX(), globalY() );
	resolutionList.move( xOffset, yOffset );
	resolutionList.ListBox().setOrange( true );

    // One entry per size: SDL lists a size once per refresh rate, and its
    // bit depth (24 for 8 bit RGB) never matches the 32 or 16 kept in the
    // preferences, so sizes are compared without it. The current size is
    // added when the display does not list it (a window of any size), so
    // that accepting the options never changes the resolution by itself.
    const int displayIndex = gos_GetWindowDisplayIndex();
    const int num_modes = gos_GetNumDisplayModes(displayIndex);
    gosASSERT(!resolutionModes && !resolutionModesStr);
    resolutionModes = new ResModes[num_modes + 1];
    resolutionModesStr = new char*[num_modes + 1];
    numResolutionModes = 0;

    for ( int i = 0; i <= num_modes; i++ ) {
        ResModes m;
        if ( i < num_modes ) {
            if ( !gos_GetDisplayModeByIndex(displayIndex, i, &m.xRes, &m.yRes, &m.bitDepth) )
                continue;
        } else {
            m.xRes = prefs.resolutionX;
            m.yRes = prefs.resolutionY;
            m.bitDepth = prefs.bitDepth;
        }
        // 4:3 only: the 800x600 screens are stretched to the window
        m.xRes = m.yRes * 4 / 3;
        if ( m.yRes < 600 || findResolution( m.xRes, m.yRes ) != -1 )
            continue;
        resolutionModes[numResolutionModes] = m;
        resolutionModesStr[numResolutionModes] = new char[64];
        S_snprintf(resolutionModesStr[numResolutionModes], 64, "%dx%d", m.xRes, m.yRes);
        resolutionList.AddItem( resolutionModesStr[numResolutionModes], 0xffffffff );
        numResolutionModes++;
    }

    /*
	for ( int i = IDS_RESOLUTION0; i < IDS_RESOLUTION9 + 1; i++ )
	{
		if ( 1!=gos_GetMachineInformation( gos_Info_ValidMode, 
			Environment.FullScreenDevice, 
			resModes[i-IDS_RESOLUTION0].xRes, 
			resModes[i-IDS_RESOLUTION0].yRes,
			resModes[i-IDS_RESOLUTION0].bitDepth) )
		{
			availableMode[i-IDS_RESOLUTION0] = false;
		}
		else
		{
			char cstr[256];
			cLoadString (i, cstr, 255 );
			resolutionList.AddItem( cstr, 0xffffffff );
		}
	}
    */

	file.close();

	path.init( artPath, "mcl_options_combobox2", ".fit" );
	if ( NO_ERR !=file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;	
	}

	getButton( MSG_RESET )->setMessageOnRelease();

	cardList.init( &file, "PlayerNameComboBox" );
	cardList.move( globalX(), globalY() );
	cardList.move( xOffset, yOffset );
	cardList.ListBox().setOrange( true );

	DWORD numDevices = 0;
	numDevices = gos_GetMachineInformation( gos_Info_NumberDevices );

	//Theoretically impossible but config would probably like to know if it happens!
	if (numDevices <= 0)
		STOP(("GameOS said there were no video cards in the system!"));

	long usableCardCount = 0;
	for (int i=0;i<numDevices;i++)
	{
		DWORD minTextureRam = 6291456;

		//If we are a Voodoo 2, we may be a 4/8 or a 4/4.  Try allowing a 4/4 to run
		// and see what happens!!  NO good has come of this!
		/*
		if ((gos_GetMachineInformation(gos_Info_GetDeviceVendorID,i) == 0x121a) &&
			(gos_GetMachineInformation(gos_Info_GetDeviceDeviceID,i) == 0x0002))
			minTextureRam = 4096000;
		*/

		if (gos_GetMachineInformation(gos_Info_GetDeviceLocalMemory, i) >= minTextureRam)
		{
			const char *deviceName = (const char*)gos_GetMachineInformation( gos_Info_GetDeviceName, i);

			// Renderer names can be long ("OpenGL 4.5 (Core Profile) Mesa
			// 25.2 (llvmpipe ...)"); the list has room for one short line
			// (about 16 characters): cut at a word boundary
			char shortName[32];
			const size_t maxLen = 16;
			if ( strlen( deviceName ) > maxLen )
			{
				size_t cut = maxLen - 3;
				while ( cut > 0 && deviceName[cut] != ' ' )
					cut--;
				if ( cut == 0 )
					cut = maxLen - 3;
				memcpy( shortName, deviceName, cut );
				strcpy( shortName + cut, "..." );
				deviceName = shortName;
			}

			//Save name to other string here.
			cardList.AddItem( deviceName, 0xffffffff );

			if ( Environment.FullScreenDevice == i )
				cardList.SelectItem( usableCardCount );

			usableCardCount++;
		}
	}

//ALL of this is a lie.  Code is now correct but I would ignore this.
// Sorry Heidi!
// -fs

//Turns out, its the same for both.

//Environment.Renderer tells you what device you are currently using as follows:
//	If the value is 0 or 1 you are using the default device or the primary display adapter (One and the same always)
//	If the value is 2 you are using the second video card.
//	If the value is 3 you are using BLADE software renderer.

//If you set the values to any of the above, you will switch to that device.


	for (int i = 0; i < buttonCount; i++ )
	{
		buttons[i].setPressFX( LOG_VIDEOBUTTONS );
		buttons[i].setHighlightFX( LOG_DIGITALHIGHLIGHT );
		buttons[i].setDisabledFX( LOG_WRONGBUTTON );
	}


	move( xOffset, yOffset );

	helpTextArrayID = 1;



	
}

int		OptionsGraphics::handleMessage( unsigned long message, unsigned long fromWho )
{
	if ( fromWho == MSG_RESET )
		reset(originalSettings);

	return 1;
}

void OptionsGraphics::render()
{

	LogisticsScreen::render();

	resolutionList.render();
	
	cardList.render();

	renderReportButton();
}

// Under the resolution list, from its left edge to the Default button
void OptionsGraphics::reportButtonRect( GUI_RECT& rect )
{
	aButton* reset = getButton( MSG_RESET );
	rect.left = (long)resolutionList.globalX();
	rect.right = reset ? (long)reset->globalX() - 16 : rect.left + (long)resolutionList.width();
	rect.top = reset ? (long)( reset->globalY() + ( reset->height() - 16 ) / 2 ) : (long)resolutionList.globalY() + 70;
	rect.bottom = rect.top + 16;
}

// Drawn as the gameplay tab's text buttons
void OptionsGraphics::renderReportButton()
{
	GUI_RECT r;
	reportButtonRect( r );
	char text[512];
	if ( reportSaved[0] )
		strcpy( text, reportSaved );
	else
		cLoadString( IDS_REPORT_BUTTON, text, 255 );
	const long mx = userInput->getMouseX(), my = userInput->getMouseY();
	const bool hovered = !bExpanded && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
	const DWORD color = hovered ? 0xffffb14a : 0xffff941e;
	drawEmptyRect( r, color, color );
	DWORD width, height;
	reportFont.getSize( width, height, text );
	const long left = r.left + 6;
	const long top = r.top + ( r.bottom - r.top - (long)height ) / 2;
	reportFont.render( text, left, top, r.right - left, r.bottom - top, color, false, 0 );
}

void OptionsGraphics::update()
{

	if ( resolutionList.IsExpanded() )
	{
		textObjects[helpTextArrayID].setText( "" );
		helpTextID = 0;
		resolutionList.update();
		if ( helpTextID )
			textObjects[helpTextArrayID].setText( helpTextID );
		bExpanded = true;
	}
	else
	{
		if ( !bExpanded )
		{
			LogisticsScreen::update();
		}

		if ( userInput->leftMouseReleased() )
			bExpanded = 0;

	}

		cardList.update();

	if ( !bExpanded && !resolutionList.IsExpanded() )
	{
		GUI_RECT r;
		reportButtonRect( r );
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		if ( mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom )
		{
			textObjects[helpTextArrayID].setText( IDS_REPORT_HELP );
			helpTextID = IDS_REPORT_HELP;
			if ( userInput->isLeftClick() )
			{
				soundSystem->playDigitalSample( LOG_SELECT );
				std::string error;
				const std::string path = report_bundle::make( &error );
				char fmt[256];
				if ( path.empty() )
				{
					fprintf( stderr, "[report] failed: %s\n", error.c_str() );
					cLoadString( IDS_REPORT_FAILED, reportSaved, 255 );
				}
				else
				{
					fprintf( stderr, "[report] saved %s\n", path.c_str() );
					cLoadString( IDS_REPORT_SAVED, fmt, 255 );
					const size_t slash = path.find_last_of( "/\\" );
					snprintf( reportSaved, sizeof(reportSaved), fmt,
						path.c_str() + ( slash == std::string::npos ? 0 : slash + 1 ) );
				}
			}
		}
	}

	if ( !mission || !strlen( mission->getMissionFileName() ) )
	{
		if ( !bExpanded )
			resolutionList.update(); // don't want to call 2x's
	}

	else if ( userInput->isLeftClick() &&
		resolutionList.pointInside( userInput->getMouseX(), userInput->getMouseY() ) )
	{
		soundSystem->playDigitalSample( LOG_WRONGBUTTON );
	}
	

}

void OptionsGraphics::begin()
{
	helpTextArrayID = 1;
	reset(prefs);

}
void OptionsGraphics::end()
{
	prefs.useWaterInterestTexture = getButton( MSG_TERRAIN_DETAIL )->isPressed(  );

	prefs.pilotVideos = getButton( MSG_PILOT_VIDS )->isPressed();
	prefs.useHighObjectDetail = getButton( MSG_OBJECT_DETAIL )->isPressed();
	prefs.useShadows = getButton( MSG_SHADOWS )->isPressed();
	prefs.useNonWeaponEffects = getButton( MSG_NON_WEAPON )->isPressed();
	prefs.useLocalShadows = getButton( MSG_LOCAL_SHADOWS )->isPressed();
	prefs.asyncMouse = getButton( MSG_ASYNC_MOUSE )->isPressed();
	prefs.renderer = getButton( MSG_HARDWARE_RASTERIZER )->isPressed() ? 0 : 3;

	int sel = resolutionList.GetSelectedItem();
	if ( sel > -1 )
	{
        gosASSERT(numResolutionModes > sel);
        if ( resolutionModes[sel].xRes != prefs.resolutionX || resolutionModes[sel].yRes != prefs.resolutionY ) {
            prefs.resolutionX = resolutionModes[sel].xRes;
            prefs.resolutionY = resolutionModes[sel].yRes;
            prefs.bitDepth = 32;
        }

        /*
		for ( int i = IDS_RESOLUTION0; i < IDS_RESOLUTION9 + 1; i++ )
		{
			if (availableMode[i-IDS_RESOLUTION0])
				actualSel++;

			if (actualSel == sel)
			{
				switch (resModes[i-IDS_RESOLUTION0].xRes)
				{
					case 640:
						prefs.resolution = 0;
						break;

					case 800:
						prefs.resolution = 1;
						break;
	
					case 1024:
						prefs.resolution = 2;
						break;

					case 1280:
						prefs.resolution = 3;
						break;

					case 1600:
						prefs.resolution = 4;
						break;
				}

				switch (resModes[i-IDS_RESOLUTION0].bitDepth)
				{
					case 16:
						prefs.bitDepth = 0;
						break;
	
					case 32:
						prefs.bitDepth = 1;
						break;
				}

				break;
			}
		}
        */
	}

    delete[] resolutionModes;
    for(int i=0;i<numResolutionModes;++i) {
        delete[] resolutionModesStr[i];
        resolutionModesStr[i] = NULL;
    }
    delete[] resolutionModesStr;

    resolutionModes = NULL;
    resolutionModesStr = NULL;
    numResolutionModes = 0;

	int index = cardList.GetSelectedItem( );
	if ( (index != -1) && (prefs.renderer != 3))
		prefs.renderer = index;

}
void OptionsGraphics::reset(const CPrefs& newPrefs)
{
	
	getButton( MSG_TERRAIN_DETAIL )->press( newPrefs.useWaterInterestTexture );
	getButton( MSG_PILOT_VIDS )->press( newPrefs.pilotVideos );
	getButton( MSG_OBJECT_DETAIL )->press( newPrefs.useHighObjectDetail );
	getButton( MSG_SHADOWS )->press( newPrefs.useShadows );
	getButton( MSG_NON_WEAPON )->press( newPrefs.useNonWeaponEffects );
	getButton( MSG_LOCAL_SHADOWS )->press( newPrefs.useLocalShadows );
	getButton( MSG_ASYNC_MOUSE )->press( newPrefs.asyncMouse );
	getButton( MSG_HARDWARE_RASTERIZER )->press( (newPrefs.renderer != 3) );

    // find index of mode
    // a size the list lacks keeps the current selection
    int index = findResolution( newPrefs.resolutionY * 4 / 3, newPrefs.resolutionY );
    if ( index != -1 )
        resolutionList.SelectItem( index );

    /*
	if (availableMode[1])
	{
		resolutionList.SelectItem( newPrefs.resolution * 2 + newPrefs.bitDepth );
	}
	else	//Assume there are no 32-bit modes available.  Not ideal, but all we can do
	{
		resolutionList.SelectItem( newPrefs.resolution );
	}
    */
}

//*************************************************************************************************

//////////////////////////////////////////////

void OptionsAudio::init(long xOffset, long yOffset)
{
	getButton( MSG_RESET )->setMessageOnRelease();

	for ( int i = 0; i < buttonCount; i++ )
	{
		if ( buttons[i].getID() != MSG_RESET )
		{
			buttons[i].setParent( NULL );
		}
	}
	move( xOffset, yOffset );

	for (int i = 0; i < buttonCount; i++ )
	{
		buttons[i].setPressFX( LOG_VIDEOBUTTONS );
		buttons[i].setHighlightFX( LOG_DIGITALHIGHLIGHT );
		buttons[i].setDisabledFX( LOG_WRONGBUTTON );

	}

	for (int i = 0; i < 5; i++ )
	{
		scrollBars[i].init( &buttons[i * 2], &buttons[i * 2 + 1], &buttons[i + 11] );
		addChild( &scrollBars[i] );
		scrollBars[i].move( -x(), -y() );
		scrollBars[i].SetScrollMax( 255 );
	}

	helpTextArrayID = 15;
	
}

int		OptionsAudio::handleMessage( unsigned long message, unsigned long fromWho )
{
	if ( fromWho == MSG_RESET )
		reset(originalSettings);

	return 1;
}

void OptionsAudio::render()
{
	LogisticsScreen::render();

	for ( int i = 0; i < 5; i++ )
	{
		scrollBars[i].render();
	}
}

void OptionsAudio::update()
{
	LogisticsScreen::update();
	for ( int i = 0; i < 5; i++ )
	{
		scrollBars[i].update();
	}
	
	//Lets update these on the fly so they can hear how much better it sounds.
	prefs.DigitalMasterVolume = scrollBars[0].GetScrollPos();
	prefs.MusicVolume = scrollBars[1].GetScrollPos();
	prefs.sfxVolume = scrollBars[2].GetScrollPos();
	prefs.RadioVolume = scrollBars[3].GetScrollPos();
	prefs.BettyVolume = scrollBars[4].GetScrollPos();

	if (sndSystem) 
	{
		sndSystem->setDigitalMasterVolume(prefs.DigitalMasterVolume);
		sndSystem->setSFXVolume(prefs.sfxVolume);
		sndSystem->setRadioVolume(prefs.RadioVolume);
		sndSystem->setMusicVolume(prefs.MusicVolume);
		sndSystem->setBettyVolume(prefs.BettyVolume);
	}
}

void OptionsAudio::begin()
{
	helpTextArrayID = 15;
	reset(prefs);

}
void OptionsAudio::end()
{
	prefs.DigitalMasterVolume = scrollBars[0].GetScrollPos();
	prefs.MusicVolume = scrollBars[1].GetScrollPos();
	prefs.sfxVolume = scrollBars[2].GetScrollPos();
	prefs.RadioVolume = scrollBars[3].GetScrollPos();
	prefs.BettyVolume = scrollBars[4].GetScrollPos();


}
void OptionsAudio::reset(const CPrefs& newPrefs)
{
	scrollBars[0].SetScrollPos( newPrefs.DigitalMasterVolume );
	scrollBars[1].SetScrollPos( newPrefs.MusicVolume );
	scrollBars[2].SetScrollPos( newPrefs.sfxVolume );
	scrollBars[3].SetScrollPos( newPrefs.RadioVolume );
	scrollBars[4].SetScrollPos( newPrefs.BettyVolume );


}

//////////////////////////////////////////////
void OptionsGamePlay::resetCamera()
{
	//Do NOT setup a camera in mission.
	// A.  We don't need it cause the option is greyed out.
	// B.  It creates a mech which will NOT be deleted until we
	// come back to logistics, at which point, THESE heaps will be gone!!
	// Then, CRASH!
	if ( mission && strlen( mission->getMissionFileName() ) )
	{
	}
	else
	{
		camera.setMech( NULL );
	}
}

void OptionsGamePlay::init(long xOffset, long yOffset)
{

	camera.init(rects[1].globalX() + xOffset, rects[1].globalY() + yOffset, 
		rects[1].globalRight() + xOffset, rects[1].globalBottom()+yOffset);

	camera.setInMission();

	getButton( MSG_BASE )->press( true );
	getButton( MSG_ACCENT )->press( 0 );

	for ( int i = 0; i < buttonCount; i++ )
	{
		buttons[i].setPressFX( LOG_VIDEOBUTTONS );
		buttons[i].setHighlightFX( LOG_DIGITALHIGHLIGHT );
		buttons[i].setDisabledFX( LOG_WRONGBUTTON );

	}

	move( xOffset, yOffset );

	aAnimButton* ammo = dynamic_cast<aAnimButton*>( getButton( MSG_UNLIMITED_AMMO ) );
	aButton* click = getButton( MSG_LEFT_CLICK );
	if ( ammo && click )
	{
		testVersions = *ammo;
		testVersions.setID( MSG_TEST_VERSIONS );
		testVersions.setText( IDS_UPDATE_TEST_CHANNEL );
		testVersions.setHelpID( 0 );
		testVersionsDY = 2.f * ( click->globalY() - ammo->globalY() );
		updateFont.init( IDS_CHAT_FONT );
		languages = gos_ListLanguages();
		showLanguageOption = languages.size() > 1;
		placeGameplayOptions();
	}

	helpTextArrayID = 2;
	
}

// Keeps the extra checkboxes aligned when the screen moves.
void OptionsGamePlay::placeGameplayOptions()
{
	aButton* ammo = getButton( MSG_UNLIMITED_AMMO );
	if ( !ammo )
		return;
	const float dx = ammo->globalX() - testVersions.globalX();
	const float dy = ammo->globalY() + testVersionsDY - testVersions.globalY();
	if ( dx || dy )
		testVersions.move( dx, dy );
}

int		OptionsGamePlay::handleMessage( unsigned long message, unsigned long fromWho )
{
	if ( fromWho >= MSG_GREEN && fromWho < MSG_ELITE+1 )
	{
		for ( int i = MSG_GREEN; i < MSG_ELITE+1; i++ )
		{
			getButton( i )->press( 0 );
		}

		getButton( fromWho )->press( true );
	}

	switch( fromWho )
	{
		case MSG_RESET:
			reset(originalSettings);
			languageIndex = 0; // English
			if ( !mission || !strlen( mission->getMissionFileName() ) )
				camera.setMechArgb( "Bushwacker", rects[36].getColor(), rects[37].getColor(), rects[37].getColor() );
			break;

		case MSG_BASE:
		case MSG_ACCENT:
			getButton( MSG_BASE )->press( 0 );
			getButton( MSG_ACCENT )->press( 0 );
			getButton( fromWho )->press( true );

		break;
	}

	return 1;
}

void OptionsGamePlay::render()
{

	LogisticsScreen::render();


	long colorToMatch = getButton( MSG_BASE )->isPressed() ? 
		rects[36].getColor() : rects[37].getColor();
	for ( int i = 4; i < 36; i++ )
	{
		if ( rects[i].getColor() == colorToMatch )
		{
			GUI_RECT tmp = { rects[i].globalX() - 2,
							rects[i].globalY() - 2,
							rects[i].globalRight() + 1,
							rects[i].globalBottom() + 1 };

			drawEmptyRect( tmp, 0xffffffff, 0xffffffff );
			break;
			
		}
	}

	rects[37].render();
	rects[36].render();

	placeGameplayOptions();
	testVersions.render();
	if ( showLanguageOption )
	{
		GUI_RECT r;
		languageButtonRect( r );
		char text[256];
		languageButtonText( languageIndex, text, sizeof(text) );
		renderTextButton( r, text, true );
	}
	renderUpdateButton();
	if ( stableButtonVisible() )
	{
		GUI_RECT r;
		stableButtonRect( r );
		char text[256];
		cLoadString( IDS_UPDATE_BUTTON_TO_STABLE, text, 255 );
		renderTextButton( r, text, true );
	}

	camera.render();

}

void OptionsGamePlay::update()
{
	camera.update();

	LogisticsScreen::update();

	placeGameplayOptions();
	testVersions.update();
	if ( showLanguageOption )
	{
		GUI_RECT r;
		languageButtonRect( r );
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		if ( userInput->isLeftClick() && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom )
		{
			soundSystem->playDigitalSample( LOG_SELECT );
			languageIndex = ( languageIndex + 1 ) % languages.size();
		}
	}
	// The channel changes at once, so the button below can offer its versions
	if ( testVersions.isPressed() != appliedTestChannel )
	{
		appliedTestChannel = testVersions.isPressed();
		gos_update::setTestChannel( appliedTestChannel );
	}
	if ( updateButtonVisible() )
	{
		if ( gos_update::status() == gos_update::Status::Available )
			gos_update::startEstimate();
		GUI_RECT r;
		updateButtonRect( r );
		char text[256];
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		if ( userInput->isLeftClick() && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom
			&& updateButtonText( text, sizeof(text) ) )
		{
			soundSystem->playDigitalSample( LOG_SELECT );
			updateButtonClicked();
		}
	}
	if ( stableButtonVisible() )
	{
		GUI_RECT r;
		stableButtonRect( r );
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		if ( userInput->isLeftClick() && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom )
		{
			soundSystem->playDigitalSample( LOG_SELECT );
			testVersions.press( false );
			appliedTestChannel = false;
			gos_update::switchToStable();
			stableDownloadPending = true;
			fprintf( stderr, "options: back to the latest stable version\n" );
		}
	}
	if ( stableDownloadPending )
	{
		const gos_update::Status st = gos_update::status();
		if ( st == gos_update::Status::Available && !gos_update::available().prerelease )
		{
			stableDownloadPending = false;
			if ( gos_update::canInstall() && gos_update::downloadStatus() == gos_update::DownloadStatus::Idle )
				gos_update::startDownload(); // the main menu offers to install it when done
		}
		else if ( st == gos_update::Status::UpToDate || st == gos_update::Status::CheckFailed ||
				  st == gos_update::Status::Disabled )
			stableDownloadPending = false;
	}
	
	aRect* pRect = getButton( MSG_BASE )->isPressed() ? 
		&rects[36] : &rects[37];

	bool bChanged = 0;
	if ( userInput->isLeftClick() )
	{
		for ( int i = 4; i < 36; i++ )
		{
			if ( rects[i].pointInside( userInput->getMouseX(),
										userInput->getMouseY() ) )
			{
				pRect->setColor( rects[i].getColor() );
				bChanged = 1;
				break;
			}
		}
	}

	if ( bChanged )
		camera.setMechArgb( "Bushwacker", rects[36].getColor(), rects[37].getColor(), rects[37].getColor() );
}

void OptionsGamePlay::begin()
{
	helpTextArrayID = 2;
	reset(prefs);
	if ( showLanguageOption )
	{
		const std::string preferred = preferredLanguage();
		initialLanguageIndex = 0;
		for ( size_t i = 0; i < languages.size(); i++ )
			if ( languages[i].code == preferred )
				initialLanguageIndex = i;
		languageIndex = initialLanguageIndex;
	}

	//Do NOT setup a camera in mission.
	// A.  We don't need it cause the option is greyed out.
	// B.  It creates a mech which will NOT be deleted until we
	// come back to logistics, at which point, THESE heaps will be gone!!
	// Then, CRASH!
	if ( mission && strlen( mission->getMissionFileName() ) )
	{
	}
	else
	{
		camera.setMechArgb( "Bushwacker", prefs.baseColor, 
			prefs.highlightColor, prefs.highlightColor );
	}
}

void OptionsGamePlay::end()
{
	for ( int i  = MSG_GREEN; i < MSG_ELITE + 1; i++ )
	{
		if ( getButton( i )->isPressed() )
			prefs.GameDifficulty = i - MSG_GREEN;
	}

	prefs.baseColor = rects[36].getColor(  );
	prefs.highlightColor = rects[37].getColor( );

	prefs.useUnlimitedAmmo = getButton( MSG_UNLIMITED_AMMO )->isPressed();
	prefs.useLeftRightMouseProfile = getButton( MSG_LEFT_CLICK )->isPressed();
	// Kept in update.ini with the rest of the update settings
	gos_update::setTestChannel( testVersions.isPressed() );

	//Do NOT setup a camera in mission.
	// A.  We don't need it cause the option is greyed out.
	// B.  It creates a mech which will NOT be deleted until we
	// come back to logistics, at which point, THESE heaps will be gone!!
	// Then, CRASH!
	if ( mission && strlen( mission->getMissionFileName() ) )
	{
	}
	else
	{
		camera.setMech( NULL );
	}

}
bool OptionsGamePlay::languagePreferenceChanged()
{
	return showLanguageOption && languageIndex != initialLanguageIndex;
}

const std::string& OptionsGamePlay::selectedLanguage()
{
	return languages[languageIndex].code;
}

// The row of the language button, where a check box would be. Wide enough
// for the longest language name, so it keeps its size when clicked; at most
// as wide as the update button
void OptionsGamePlay::languageButtonRect( GUI_RECT& rect )
{
	aButton* ammo = getButton( MSG_UNLIMITED_AMMO );
	rect.left = (long)ammo->globalX();
	rect.top = (long)( ammo->globalY() + 1.5f * testVersionsDY + ( ammo->height() - 16 ) / 2 );
	long textWidth = 220 - 12;
	for ( size_t i = 0; i < languages.size(); i++ )
	{
		char text[256];
		languageButtonText( i, text, sizeof(text) );
		DWORD width, height;
		updateFont.getSize( width, height, text );
		textWidth = std::max( textWidth, (long)width );
	}
	rect.right = rect.left + std::min( textWidth + 12, 340L );
	rect.bottom = rect.top + 16;
}

// "LANGUAGE: <name>": the running language by its own name, the others by
// their English names (the running language's font may lack their letters)
void OptionsGamePlay::languageButtonText( size_t language, char* text, size_t size )
{
	const gos_LanguageInfo& choice = languages[language];
	const char* name = choice.code == gos_LanguageCode() ? choice.name.c_str() : choice.englishName.c_str();
	char fmt[256];
	cLoadString( IDS_OPTION_LANGUAGE, fmt, 255 );
	snprintf( text, size, fmt, name );
}

void OptionsGamePlay::reset(const CPrefs& newPrefs)
{
	for ( int i  = MSG_GREEN; i < MSG_ELITE + 1; i++ )
	{
		getButton( i )->press( 0 );
	}

	getButton( MSG_GREEN + newPrefs.GameDifficulty )->press( true );

	// The preference files store the colors without alpha, the swatches with it.
	rects[36].setColor( newPrefs.baseColor | 0xff000000 );
	rects[37].setColor( newPrefs.highlightColor | 0xff000000 );

	getButton( MSG_UNLIMITED_AMMO )->press( newPrefs.useUnlimitedAmmo );
	getButton( MSG_LEFT_CLICK )->press( newPrefs.useLeftRightMouseProfile );
	appliedTestChannel = gos_update::testChannel();
	testVersions.press( appliedTestChannel );
}

bool OptionsGamePlay::updateButtonVisible()
{
	if ( !getButton( MSG_UNLIMITED_AMMO ) )
		return false;
	return testVersions.isPressed() || gos_update::status() == gos_update::Status::Available ||
		gos_update::switchingToStable();
}

bool OptionsGamePlay::stableButtonVisible()
{
	if ( !getButton( MSG_UNLIMITED_AMMO ) )
		return false;
	return gos_update::isTestVersion( MC2_VERSION ) && !gos_update::switchingToStable() &&
		gos_update::status() != gos_update::Status::Disabled;
}

// At the right end of the test versions row, above the update button's
// right edge (the label leaves room there; the rows below are taken)
void OptionsGamePlay::stableButtonRect( GUI_RECT& rect )
{
	updateButtonRect( rect );
	rect.left = rect.right - 136;
	rect.top = (long)( testVersions.globalY() + ( testVersions.height() - 16 ) / 2 );
	rect.bottom = rect.top + 16;
}

// The row below the last check box, as wide as the check box column
void OptionsGamePlay::updateButtonRect( GUI_RECT& rect )
{
	aButton* ammo = getButton( MSG_UNLIMITED_AMMO );
	const float row = showLanguageOption ? 1.95f : 1.45f;
	rect.left = (long)ammo->globalX();
	rect.top = (long)( ammo->globalY() + row * testVersionsDY );
	rect.right = rect.left + 340;
	rect.bottom = rect.top + 16;
}

bool OptionsGamePlay::updateButtonText( char* text, size_t size )
{
	char fmt[256];
	const gos_update::Status st = gos_update::status();
	const gos_update::DownloadStatus ds = gos_update::downloadStatus();
	const std::string version = gos_update::available().version;
	if ( st == gos_update::Status::Available && ds == gos_update::DownloadStatus::Downloading )
	{
		int64_t received = 0, total = 0;
		if ( gos_update::downloadBytes( &received, &total ) )
		{
			cLoadString( gos_update::downloadReconnecting() ? IDS_UPDATE_BUTTON_RECONNECTING : IDS_UPDATE_BUTTON_DOWNLOADING, fmt, 255 );
			snprintf( text, size, fmt, version.c_str(), gos_update::formatProgress( received, total ).c_str(),
				(int)( gos_update::downloadProgress() * 100.f ) );
		}
		else
		{
			cLoadString( IDS_UPDATE_PREPARING, fmt, 255 );
			snprintf( text, size, fmt, version.c_str() );
		}
		return false;
	}
	if ( st == gos_update::Status::Available && ds == gos_update::DownloadStatus::Ready )
	{
		cLoadString( IDS_UPDATE_BUTTON_READY, fmt, 255 );
		snprintf( text, size, fmt, version.c_str() );
		return false;
	}
	if ( st == gos_update::Status::Available && ds == gos_update::DownloadStatus::Failure )
	{
		cLoadString( IDS_UPDATE_BUTTON_RETRY, text, (int)size - 1 );
		return true;
	}
	if ( st == gos_update::Status::Available )
	{
		const bool install = gos_update::canInstall();
		cLoadString( install ? IDS_UPDATE_BUTTON_INSTALL : IDS_UPDATE_BUTTON_PAGE, fmt, 255 );
		snprintf( text, size, fmt, version.c_str() );
		int64_t bytes = 0;
		if ( install && gos_update::downloadEstimate( &bytes ) )
		{
			const size_t len = strlen( text );
			snprintf( text + len, size - len, " (%s)", gos_update::formatSize( bytes ).c_str() );
		}
		return true;
	}
	if ( st == gos_update::Status::UpToDate )
	{
		cLoadString( IDS_UPDATE_BUTTON_UP_TO_DATE, fmt, 255 );
		snprintf( text, size, fmt, MC2_VERSION );
		return true;
	}
	if ( st == gos_update::Status::CheckFailed )
	{
		cLoadString( IDS_UPDATE_BUTTON_FAILED, text, (int)size - 1 );
		return true;
	}
	cLoadString( st == gos_update::Status::Disabled ? IDS_UPDATE_BUTTON_OFF : IDS_UPDATE_BUTTON_CHECKING,
		text, (int)size - 1 );
	return false;
}

void OptionsGamePlay::updateButtonClicked()
{
	const gos_update::Status st = gos_update::status();
	if ( st == gos_update::Status::Available )
	{
		if ( gos_update::canInstall() )
			gos_update::startDownload(); // the main menu offers to install it when done
		else
			gos_OpenURL( gos_update::available().url.c_str() );
	}
	else if ( st == gos_update::Status::UpToDate || st == gos_update::Status::CheckFailed )
		gos_update::checkNow();
}

void OptionsGamePlay::renderUpdateButton()
{
	if ( !updateButtonVisible() )
		return;
	GUI_RECT r;
	updateButtonRect( r );
	char text[256];
	const bool clickable = updateButtonText( text, sizeof(text) );
	renderTextButton( r, text, clickable );
}

void OptionsGamePlay::renderTextButton( const GUI_RECT& r, const char* text, bool clickable )
{
	const long mx = userInput->getMouseX(), my = userInput->getMouseY();
	const bool hovered = clickable && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
	// Colors as the check box labels
	const DWORD foreground = hovered ? 0xffffb14a : clickable ? 0xffff941e : 0xff858585;
	if ( clickable )
	{
		const DWORD border = hovered ? 0xffffb14a : 0xffff941e;
		drawEmptyRect( r, border, border );
	}
	DWORD width, height;
	updateFont.getSize( width, height, text );
	const long left = r.left + 6;
	const long top = r.top + ( r.bottom - r.top - (long)height ) / 2;
	updateFont.render( text, left, top, r.right - left + 16, r.bottom - top, foreground, false, 0 );
}

//*************************************************************************************************
// Options > Mods

static bool pointIn( const GUI_RECT& r )
{
	const long mx = userInput->getMouseX(), my = userInput->getMouseY();
	return mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
}

// A mod's name or description in the current language (mod.ini name.<code>)
static const std::string& inLanguage( const std::map<std::string, std::string>& texts, const std::string& fallback )
{
	std::string code = gos_LanguageCode();
	for ( char& c : code )
		c = (char)tolower( (unsigned char)c );
	auto it = texts.find( code );
	return it != texts.end() ? it->second : fallback;
}

void OptionsMods::init( const GUI_RECT& r )
{
	area = r;
	font.init( IDS_CHAT_FONT );
	helpTextArrayID = 0;
}

void OptionsMods::begin()
{
	pending.clear();
	for ( const gos_ModInfo& m : gos_ModsInstalled() )
		if ( !m.id.empty() )
			pending[m.id] = m.on;
	selected = gos_ModsInstalled().empty() ? -1 : 0;
	firstRow = 0;
	applyClicked = false;
	message.clear();
	refreshProblems();
}

bool OptionsMods::canChange() const
{
	return !gos_ModsFromCommandLine() && !gos_ModsUserFolder().empty();
}

bool OptionsMods::isOn( const std::string& id ) const
{
	auto it = pending.find( id );
	return it != pending.end() && it->second;
}

bool OptionsMods::dirty() const
{
	for ( const gos_ModInfo& m : gos_ModsInstalled() )
		if ( !m.id.empty() && isOn( m.id ) != m.on )
			return true;
	return false;
}

void OptionsMods::discard()
{
	begin();
}

std::string OptionsMods::pendingText() const
{
	std::string s;
	for ( const auto& kv : pending )
		s += ( s.empty() ? "" : " " ) + kv.first + ( kv.second ? "=on" : "=off" );
	return s;
}

// Turning a mod on turns on the mods it needs; turning one off turns off the
// mods that need it. The message line says what changed by itself.
void OptionsMods::setOn( const std::string& id, bool on )
{
	const std::vector<gos_ModInfo>& mods = gos_ModsInstalled();
	auto nameOf = [&]( const std::string& mid ) {
		for ( const gos_ModInfo& m : mods )
			if ( m.id == mid )
				return inLanguage( m.names, m.name );
		return mid;
	};
	message.clear();
	std::vector<std::string> queue( 1, id );
	pending[id] = on;
	for ( size_t i = 0; i < queue.size(); i++ )
	{
		for ( const gos_ModInfo& m : mods )
		{
			if ( m.id.empty() )
				continue;
			std::string other, needer, needed;
			if ( on && m.id == queue[i] )
			{
				for ( const std::string& n : m.needs )
					if ( pending.count( n ) && !pending[n] )
					{
						pending[n] = true;
						queue.push_back( n );
						other = n; needer = m.id;
					}
			}
			else if ( !on && pending[m.id] &&
					  std::find( m.needs.begin(), m.needs.end(), queue[i] ) != m.needs.end() )
			{
				pending[m.id] = false;
				queue.push_back( m.id );
				other = m.id; needed = queue[i];
			}
			if ( !other.empty() )
			{
				char fmt[256], line[512];
				cLoadString( on ? IDS_MODS_ALSO_ON : IDS_MODS_ALSO_OFF, fmt, 255 );
				snprintf( line, sizeof( line ), fmt, nameOf( other ).c_str(),
						  nameOf( on ? needer : needed ).c_str() );
				message = line;
			}
		}
	}
	refreshProblems();
	fprintf( stderr, "[mods] %s %s (pending: %s)\n", id.c_str(), on ? "on" : "off", pendingText().c_str() );
}

void OptionsMods::refreshProblems()
{
	problems = canChange() ? gos_ModsCheckChoice( pending ) : std::vector<std::string>();
}

bool OptionsMods::canApply() const
{
	return canChange() && dirty() && problems.empty();
}

bool OptionsMods::applyRequested()
{
	const bool r = applyClicked;
	applyClicked = false;
	return r;
}

bool OptionsMods::save()
{
	std::string error;
	if ( !gos_ModsSaveChoice( pending, &error ) )
	{
		fprintf( stderr, "[mods] cannot save the choice: %s\n", error.c_str() );
		return false;
	}
	fprintf( stderr, "[mods] saved: %s\n", pendingText().c_str() );
	return true;
}

GUI_RECT OptionsMods::rowRect( int row ) const
{
	GUI_RECT r = { area.left + 12, area.top + 34 + ( row - firstRow ) * ROW_HEIGHT, area.right - 34, 0 };
	r.bottom = r.top + ROW_HEIGHT - 2;
	return r;
}

GUI_RECT OptionsMods::upRect() const
{
	GUI_RECT r = { area.right - 28, area.top + 34, area.right - 12, area.top + 50 };
	return r;
}

GUI_RECT OptionsMods::downRect() const
{
	GUI_RECT r = { area.right - 28, area.top + 34 + VISIBLE_ROWS * ROW_HEIGHT - 18, area.right - 12,
				   area.top + 34 + VISIBLE_ROWS * ROW_HEIGHT - 2 };
	return r;
}

GUI_RECT OptionsMods::folderRect() const
{
	GUI_RECT r = { area.right - 192, area.top + 8, area.right - 12, area.top + 26 };
	return r;
}

GUI_RECT OptionsMods::applyRect() const
{
	GUI_RECT r = { area.right - 132, area.bottom - 30, area.right - 12, area.bottom - 10 };
	return r;
}

void OptionsMods::text( const char* s, long x, long y, long w, long h, DWORD color )
{
	font.render( s, x, y, w, h, color, false, 0 );
}

// Same look as the gameplay tab's text buttons
void OptionsMods::button( const GUI_RECT& r, const char* s, bool clickable )
{
	const bool hovered = clickable && pointIn( r );
	const DWORD foreground = hovered ? 0xffffb14a : clickable ? 0xffff941e : 0xff858585;
	const DWORD border = hovered ? 0xffffb14a : clickable ? 0xffff941e : 0xff858585;
	drawEmptyRect( r, border, border );
	DWORD width, height;
	font.getSize( width, height, s );
	const long left = r.left + ( r.right - r.left - (long)width ) / 2;
	const long top = r.top + ( r.bottom - r.top - (long)height ) / 2;
	text( s, left, top, (long)width + 16, r.bottom - top, foreground );
}

void OptionsMods::render()
{
	const DWORD orange = 0xffff941e, grey = 0xff858585, red = 0xffff4040, white = 0xffffffff;
	char buf[512], fmt[256];
	const std::vector<gos_ModInfo>& mods = gos_ModsInstalled();

	cLoadString( IDS_MODS_TITLE, buf, 255 );
	text( buf, area.left + 12, area.top + 10, 300, 18, orange );
	cLoadString( IDS_MODS_OPEN_FOLDER, buf, 255 );
	button( folderRect(), buf, !gos_ModsUserFolder().empty() );

	// the list
	GUI_RECT list = { area.left + 8, area.top + 31, area.right - 8, area.top + 34 + VISIBLE_ROWS * ROW_HEIGHT };
	drawEmptyRect( list, 0xffff941e, 0xffff941e );
	for ( int i = firstRow; i < (int)mods.size() && i < firstRow + VISIBLE_ROWS; i++ )
	{
		const gos_ModInfo& m = mods[i];
		const GUI_RECT r = rowRect( i );
		if ( i == selected )
			drawRect( r, 0xff4a2a08 );
		const bool usable = m.problem.empty() && canChange();
		const bool on = m.id.empty() ? false : isOn( m.id );
		GUI_RECT box = { r.left + 2, r.top + 2, r.left + 14, r.top + 14 };
		drawEmptyRect( box, usable ? 0xffff941e : 0xff858585, usable ? 0xffff941e : 0xff858585 );
		if ( on )
		{
			GUI_RECT tick = { box.left + 3, box.top + 3, box.right - 2, box.bottom - 2 };
			drawRect( tick, usable ? 0xffff941e : 0xff858585 );
		}
		text( inLanguage( m.names, m.name ).c_str(), r.left + 22, r.top + 2, 300, 14, m.problem.empty() ? white : grey );
		text( m.version.c_str(), r.left + 330, r.top + 2, 70, 14, grey );
		int state = 0;
		DWORD stateColor = orange;
		if ( !m.problem.empty() )
			state = IDS_MODS_STATE_BROKEN, stateColor = red;
		else if ( on != m.on )
			state = on ? IDS_MODS_STATE_ON_NEXT : IDS_MODS_STATE_OFF_NEXT;
		else if ( m.active )
			state = IDS_MODS_STATE_ACTIVE;
		else if ( on )
			state = IDS_MODS_STATE_NOT_LOADED, stateColor = red;
		if ( state )
		{
			cLoadString( state, buf, 255 );
			text( buf, r.left + 400, r.top + 2, r.right - r.left - 400, 14, stateColor );
		}
	}
	if ( (int)mods.size() > VISIBLE_ROWS )
	{
		button( upRect(), "^", firstRow > 0 );
		button( downRect(), "v", firstRow + VISIBLE_ROWS < (int)mods.size() );
	}

	// details of the selected mod, or the folder
	const long detailTop = list.bottom + 6;
	const long width = area.right - area.left - 24;
	if ( selected >= 0 && selected < (int)mods.size() )
	{
		const gos_ModInfo& m = mods[selected];
		if ( !m.id.empty() )
		{
			cLoadString( IDS_MODS_DETAILS, fmt, 255 );
			snprintf( buf, sizeof( buf ), fmt, m.version.c_str(), m.author.empty() ? "-" : m.author.c_str() );
			text( buf, area.left + 12, detailTop, width, 14, grey );
		}
		const std::string& more = m.problem.empty() ? inLanguage( m.descriptions, m.description ) : m.problem;
		text( more.c_str(), area.left + 12, detailTop + 16, width, 32, m.problem.empty() ? white : red );
	}
	else
	{
		cLoadString( mods.empty() ? IDS_MODS_NONE : IDS_MODS_FOLDER, fmt, 255 );
		snprintf( buf, sizeof( buf ), fmt, gos_ModsUserFolder().c_str() );
		text( buf, area.left + 12, detailTop, width, 48, grey );
	}

	// state of the choice
	std::string line;
	DWORD lineColor = orange;
	if ( !canChange() )
	{
		cLoadString( IDS_MODS_COMMAND_LINE, buf, 255 );
		line = buf;
	}
	else if ( !problems.empty() )
	{
		cLoadString( IDS_MODS_CANNOT_APPLY, fmt, 255 );
		snprintf( buf, sizeof( buf ), fmt, problems[0].c_str() );
		line = buf;
		lineColor = red;
	}
	else if ( !message.empty() )
		line = message;
	else if ( dirty() )
	{
		cLoadString( IDS_MODS_APPLY_HINT, buf, 255 );
		line = buf;
	}
	else if ( mods.empty() )
	{
		cLoadString( IDS_MODS_FOLDER, fmt, 255 );
		snprintf( buf, sizeof( buf ), fmt, gos_ModsUserFolder().c_str() );
		line = buf;
		lineColor = grey;
	}
	text( line.c_str(), area.left + 12, area.bottom - 34, applyRect().left - area.left - 20, 30, lineColor );
	cLoadString( IDS_MODS_APPLY, buf, 255 );
	button( applyRect(), buf, canApply() );
}

void OptionsMods::update()
{
	const std::vector<gos_ModInfo>& mods = gos_ModsInstalled();
	const int rows = (int)mods.size();
	const long wheel = userInput->getMouseWheelDelta();
	if ( wheel && rows > VISIBLE_ROWS )
		firstRow = std::max( 0, std::min( rows - VISIBLE_ROWS, firstRow + ( wheel > 0 ? -1 : 1 ) ) );
	if ( !userInput->isLeftClick() )
		return;

	if ( rows > VISIBLE_ROWS && pointIn( upRect() ) && firstRow > 0 )
	{
		firstRow--;
		return;
	}
	if ( rows > VISIBLE_ROWS && pointIn( downRect() ) && firstRow + VISIBLE_ROWS < rows )
	{
		firstRow++;
		return;
	}
	if ( pointIn( folderRect() ) && !gos_ModsUserFolder().empty() )
	{
		soundSystem->playDigitalSample( LOG_SELECT );
		const std::string url = "file://" + gos_ModsUserFolder();
		fprintf( stderr, "[mods] open folder %s\n", gos_ModsUserFolder().c_str() );
		gos_OpenURL( url.c_str() );
		return;
	}
	if ( pointIn( applyRect() ) )
	{
		if ( canApply() )
		{
			soundSystem->playDigitalSample( LOG_SELECT );
			applyClicked = true;
		}
		else
			soundSystem->playDigitalSample( LOG_WRONGBUTTON );
		return;
	}
	for ( int i = firstRow; i < rows && i < firstRow + VISIBLE_ROWS; i++ )
	{
		const GUI_RECT r = rowRect( i );
		if ( !pointIn( r ) )
			continue;
		selected = i;
		const gos_ModInfo& m = mods[i];
		const GUI_RECT box = { r.left, r.top, r.left + 18, r.bottom };
		if ( pointIn( box ) )
		{
			if ( m.id.empty() || !m.problem.empty() || !canChange() )
				soundSystem->playDigitalSample( LOG_WRONGBUTTON );
			else
			{
				soundSystem->playDigitalSample( LOG_SELECT );
				setOn( m.id, !isOn( m.id ) );
			}
		}
		return;
	}
}

//*************************************************************************************************

//////////////////////////////////////////////

void OptionsHotKeys::init(long xOffset, long yOffset)
{


	hotKeyList.init( rects[0].x(), rects[0].y(), rects[0].width(), rects[0].height() );	
	helpTextArrayID = 2;
	padFont.init( IDS_CHAT_FONT );
	HotKeyListItem::init();
	hotKeyList.setOrange(true);
	bShowDlg = 0;

	move( xOffset, yOffset );
	hotKeyList.move( xOffset, yOffset );
	helpTextArrayID = 2;
}

int		OptionsHotKeys::handleMessage( unsigned long message, unsigned long fromWho )
{
	switch( fromWho )
	{
		case MSG_RESET:
			reset(true);
			break;
	}

	return 1;
}

void OptionsHotKeys::render()
{

	hotKeyList.render();
	LogisticsScreen::render();
	renderPadButton( 0 );
	renderPadButton( 1 );

	if ( bShowDlg )
	{
		LogisticsOKDialog::instance()->render();
	}
}

// Under the list, left of the Default button: gamepad on/off, cursor speed
void OptionsHotKeys::padButtonRect( int which, GUI_RECT& rect )
{
	rect.left = (long)hotKeyList.globalX() + ( which ? 180 : 0 );
	rect.top = (long)hotKeyList.globalBottom() + 10;
	rect.right = rect.left + ( which ? 250 : 170 );
	rect.bottom = rect.top + 16;
}

// Drawn as the gameplay tab's text buttons
void OptionsHotKeys::renderPadButton( int which )
{
	GUI_RECT r;
	padButtonRect( which, r );
	char text[256];
	if ( which )
	{
		char fmt[256];
		cLoadString( IDS_OPTION_GAMEPAD_SPEED, fmt, 255 );
		snprintf( text, sizeof(text), fmt, (int)padSpeed );
	}
	else
		cLoadString( padEnabled ? IDS_OPTION_GAMEPAD_ON : IDS_OPTION_GAMEPAD_OFF, text, 255 );
	const long mx = userInput->getMouseX(), my = userInput->getMouseY();
	const bool hovered = !bShowDlg && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
	const DWORD foreground = hovered ? 0xffffb14a : 0xffff941e;
	const DWORD border = hovered ? 0xffffb14a : 0xffff941e;
	drawEmptyRect( r, border, border );
	DWORD width, height;
	padFont.getSize( width, height, text );
	const long left = r.left + 6;
	const long top = r.top + ( r.bottom - r.top - (long)height ) / 2;
	padFont.render( text, left, top, r.right - left + 16, r.bottom - top, foreground, false, 0 );
}

void OptionsHotKeys::update()
{
	if ( !bShowDlg && userInput->isLeftClick() )
	{
		static const long speeds[] = { 50, 75, 100, 150, 200 };
		const long mx = userInput->getMouseX(), my = userInput->getMouseY();
		for ( int which = 0; which < 2; which++ )
		{
			GUI_RECT r;
			padButtonRect( which, r );
			if ( mx < r.left || mx > r.right || my < r.top || my > r.bottom )
				continue;
			soundSystem->playDigitalSample( LOG_SELECT );
			if ( which == 0 )
				padEnabled = !padEnabled;
			else
			{
				int next = 0;
				for ( int i = 0; i < 5; i++ )
					if ( speeds[i] == padSpeed )
						next = ( i + 1 ) % 5;
				padSpeed = speeds[next];
			}
			fprintf( stderr, "options: gamepad %s, cursor speed %ld%%\n", padEnabled ? "on" : "off", padSpeed );
		}
	}

	if ( bShowDlg )
	{
		LogisticsOKDialog::instance()->update();
		if ( LogisticsOKDialog::instance()->isDone() )
		{
			bShowDlg = 0;
			if ( LogisticsDialog::YES == LogisticsOKDialog::instance()->getStatus() )
			{
				char keysString[256];
				keysString[0] = 0;

				makeKeyString( curHotKey, keysString );

				
				long index = hotKeyList.GetSelectedItem();
				long oldKey = -1;
				
				if ( index > -1 )
				{
					HotKeyListItem* pItemToSet = (HotKeyListItem*)hotKeyList.GetItem( index );
					// now I've got to find the other one with th new key and set it to the old key
					for ( int i = 0; i < hotKeyList.GetItemCount(); i++ )
					{
						HotKeyListItem* pTmpItem = (HotKeyListItem*)hotKeyList.GetItem( i );
						if ( pTmpItem->getHotKey() == curHotKey  && pTmpItem != pItemToSet )
						{

							// first we've got to see if we can set to the default
							long*	defaultKeys = MissionInterfaceManager::getOldKeys();
							int defaultKey = defaultKeys[pTmpItem->getCommand()];
							for ( int j = 0; j < hotKeyList.GetItemCount(); j++ )
							{
								HotKeyListItem* pCheckItem = (HotKeyListItem*)hotKeyList.GetItem( j );
								if ( pCheckItem->getHotKey() == defaultKey )
								{
									defaultKey = -1;
									break;
								}
							}			 			

							if ( defaultKey != -1 )
								oldKey = defaultKey;
							else if ( pItemToSet )
								oldKey = pItemToSet->getHotKey();

							char tmpKeyStr[256];
							tmpKeyStr[0] = 0;
							makeKeyString( oldKey, tmpKeyStr );
							pTmpItem->setHotKey( oldKey );
							pTmpItem->setKey( tmpKeyStr );
						}
					}
					pItemToSet->setKey( keysString );
					pItemToSet->setHotKey( curHotKey );
					hotKeyList.SelectItem( -1 );
				}



			}
		}

		return;
	}
	LogisticsScreen::update();
	
	hotKeyList.update();

	long tmpKey = 1;

	while( tmpKey ) // empty out keyboard buffers...
	{
		int index = hotKeyList.GetSelectedItem( );
		tmpKey = 0;

		if ( index > -1 )
		{
			HotKeyListItem* pItem = (HotKeyListItem*)hotKeyList.GetItem( index );
			tmpKey = gos_GetKey();

			if ( tmpKey )
			{
				char hotKeyString[256];
				hotKeyString[0] = 0;

				if ( 0 != makeInputKeyString( tmpKey, hotKeyString ) )
					return;

				curHotKey = tmpKey;
				// check and see if anyone else is using this one...
				for ( int i = 0; i < hotKeyList.GetItemCount(); i++ )
				{
					HotKeyListItem* pTmpItem = (HotKeyListItem*)hotKeyList.GetItem( i );
					if ( pTmpItem->getHotKey() == curHotKey  && pTmpItem != pItem )
					{
						LogisticsOKDialog::instance()->setText( IDS_OPTIONS_HOTKEY_ERROR, IDS_DIALOG_NO, IDS_DIALOG_YES  );
						LogisticsOKDialog::instance()->begin();
						bShowDlg = true;
						// Leave the key loop: the dialog decides what happens to
						// this key; reading on would ask again for the same item.
						tmpKey = 0;
						break;
					}

				}
				
				if ( !bShowDlg )
				{
					pItem->setHotKey( tmpKey );
					pItem->setKey( hotKeyString );
					hotKeyList.SelectItem( -1 );
				}
			}

		}
	}
}

void OptionsHotKeys::makeKeyString( long newKey, char* keysString )
{
	char shift[32];
	char control[32];
	char alt[32];

	cLoadString( IDS_SHIFT, shift, 31 );
	cLoadString( IDS_CONTROL, control, 31 );
	cLoadString( IDS_ALT, alt, 31 );

	long key = newKey;
	const char* pKey = gos_DescribeKey( (key & 0x000fffff) << 8 );

	if ( ((key & SHIFT)) )
	{
		strcat( keysString, shift );
		strcat( keysString, " + " );
	}

	if ( ((key & CTRL)) )
	{
		strcat( keysString, control );
		strcat( keysString, " + " );
	}
		
	if ( ((key & ALT)) )
	{
		strcat( keysString, alt );
		strcat( keysString, " + " );
	}	
	
	strcat( keysString, pKey );

}


int OptionsHotKeys::makeInputKeyString( long& tmpKey, char* hotKeyString )
{
		const char* pText = gos_DescribeKey( tmpKey & 0x0001ff00 );

		long tmp = ( tmpKey >> 8 ) & 0x01ff;
		if ( tmp == KEY_LSHIFT || tmp == KEY_LMENU || tmp == KEY_LCONTROL )
			return -1;

		long hotKey = tmp;

		bool shiftDn = userInput->shift();
		if ( shiftDn )
		{
			char shift[32];
			cLoadString( IDS_SHIFT, shift, 31 );

			hotKey |= SHIFT;
			strcat( hotKeyString, shift );
			strcat( hotKeyString, " + " );
		}
		bool ctrlDn = userInput->ctrl();
		if ( ctrlDn )
		{
			char control[32];
			cLoadString( IDS_CONTROL, control, 31 );

			hotKey |= CTRL;
			strcat( hotKeyString, control );
			strcat( hotKeyString, " + " );
		}
		bool altDn = userInput->alt();

		if ( altDn )
		{
			char alt[32];
			cLoadString( IDS_ALT, alt, 31 );

			hotKey |= ALT;
			strcat( hotKeyString, alt );
			strcat( hotKeyString, " + " );
		}

		strcat( hotKeyString, pText );
		tmpKey = hotKey;

		return 0;
}

void OptionsHotKeys::begin()
{
	helpTextArrayID = 2;
	reset(0);

}
void OptionsHotKeys::end()
{
	prefs.useGamepad = padEnabled;
	prefs.gamepadCursorSpeed = padSpeed;

	for ( int i= 0; i < hotKeyList.GetItemCount(); i++ )
	{
		HotKeyListItem* pItem = (HotKeyListItem*)hotKeyList.GetItem( i );
		if ( pItem )
		{
			int Command = pItem->getCommand();
			int Key = pItem->getHotKey();

			MissionInterfaceManager::setHotKey( Command, (gosEnum_KeyIndex)(Key & 0x000ffff), 
				Key & SHIFT,Key & CTRL, Key & ALT );
		}
	}

	bShowDlg= 0;

	hotKeyList.removeAllItems( true );
//	MissionInterfaceManager::setHotKey( 
}
void OptionsHotKeys::reset( bool useOld )
{
	// Default: the gamepad on at normal speed; otherwise as saved
	padEnabled = useOld ? true : prefs.useGamepad;
	padSpeed = useOld ? 100 : prefs.gamepadCursorSpeed;

	hotKeyList.removeAllItems( true );
	char shift[32];
	char control[32];
	char alt[32];
	char descText[128];
	char keysString[128];

	cLoadString( IDS_SHIFT, shift, 31 );
	cLoadString( IDS_CONTROL, control, 31 );
	cLoadString( IDS_ALT, alt, 31 );

	MissionInterfaceManager::Command* commands = MissionInterfaceManager::getCommands();
	long*	oldKeys = MissionInterfaceManager::getOldKeys();
	for ( int i = 0; i < MAX_COMMAND; i++ )
	{
		if ( commands[i].hotKeyDescriptionText != -1 )
		{
			keysString[0] = 0;
			cLoadString( commands[i].hotKeyDescriptionText, descText, 127 );
			long key = useOld ? oldKeys[i] : commands[i].key;
			makeKeyString( key, keysString );

			HotKeyListItem* item = new HotKeyListItem();
			item->setDescription( descText );
			item->setKey( keysString );		
			item->setHotKey( key );
			item->setCommand( i );
			hotKeyList.AddItem( item );
			


		}
	}
}

//*************************************************************************************************

ScrollX::ScrollX()
{
	scrollMax = 0;
	scrollPos = 0;
	lastX = 0;
	scrollInc = 1;
	pageInc = 5;
}

long ScrollX::init(aButton* pLeft, aButton* pRight, aButton* pTab)
{

	aObject::init( pLeft->globalX(), pLeft->top(), 
		pRight->globalRight() - pLeft->globalX(), 
		pRight->bottom() - pRight->top() );

	buttons[0] = pLeft;
	buttons[1] = pRight;
	buttons[2] = pTab;

	pLeft->setPressFX( -1 );
	pLeft->setHighlightFX( -1 );
	pLeft->setDisabledFX( -1 );

	for ( int i = 0; i < 3; i++ )
		buttons[i]->setHoldTime( .01f );

	pLeft->moveTo( 0, 0 );
	pRight->moveTo( width() - pRight->width(), 0 );
	pTab->moveTo( pLeft->width() + 1, -1 );

	addChild( pLeft );
	addChild( pRight );
	addChild( pTab );

	setColor( 0 );


	return (NO_ERR);
}



void ScrollX::SetScrollMax(float newMax)
{
	scrollMax = newMax;
	buttons[2]->showGUIWindow(newMax != 0);
	ResizeAreas();
}	

void ScrollX::SetScrollPos(float newPos)
{
	if (newPos < 0)
		newPos = 0;
	if (newPos > scrollMax)
		newPos = scrollMax;
	scrollPos = newPos;
	ResizeAreas();	
	
}

void ScrollX::SetScroll( long newScrollPos )
{
	if ( newScrollPos < 0 )
		newScrollPos = 0;

	if ( newScrollPos > scrollMax )
		newScrollPos = scrollMax;

	if ( getParent() )
		getParent()->handleMessage( aMSG_SCROLLTO, newScrollPos );
	
	SetScrollPos( newScrollPos );

}
void ScrollX::update()
{
	long mouseX = userInput->getMouseX();
	long mouseY = userInput->getMouseY();

		if ( userInput->isLeftDrag() && lastX ) // dragging the little tab
		{
			float delta = (float)mouseX - (buttons[0]->globalX() + buttons[0]->width() );
			// figure out what this translates to
			float physicalRange = width() - buttons[0]->width() - buttons[1]->width() - buttons[2]->width();
			float RealRange = scrollMax;
			if ( !physicalRange )
				physicalRange = RealRange;
			float newScrollPos = .5 + (delta)*RealRange/physicalRange;
			if ( newScrollPos < 0 )
				newScrollPos = 0;
			if ( newScrollPos > scrollMax )
				newScrollPos = scrollMax;
			getParent()->handleMessage( aMSG_SCROLLTO, newScrollPos );


			SetScrollPos( newScrollPos );

		}
		else if ( pointInside( mouseX, mouseY ) )
		{
	
			if ( userInput->isLeftClick() || gos_GetKeyStatus(KEY_LMOUSE) == KEY_HELD )
			{
				lastX = 0;
				if ( buttons[2]->pointInside( mouseX, mouseY ) && 
					buttons[2]->pointInside( userInput->getMouseDragX(), userInput->getMouseDragY() ) )
					lastX = mouseX;
				else if ( getParent() )
				{
					buttons[2]->press( 0 );
					if ( !buttons[0]->pointInside( mouseX, mouseY )
						&& !buttons[1]->pointInside( mouseX, mouseY )
						&& pointInside(userInput->getMouseDragX(), userInput->getMouseDragY()) )
					{
						float physicalRange = width() - buttons[0]->width() - buttons[1]->width() - buttons[2]->width();
						float RealRange = scrollMax;
						float delta = (float)mouseX - (buttons[0]->globalX() + buttons[0]->width());
				
						// if above the thumb, page up, otherwise page down
						if ( mouseY < buttons[2]->top() )
						{
							float newScrollPos = (delta)*RealRange/physicalRange;
							if ( scrollPos - newScrollPos > pageInc )
							{
								newScrollPos = scrollPos - pageInc;
							}
							getParent()->handleMessage( aMSG_SCROLLTO, newScrollPos );
							SetScrollPos( newScrollPos );
						}
						else
						{
							float newScrollPos = (delta)*RealRange/physicalRange;
							if (  newScrollPos - scrollPos > pageInc )
							{
								newScrollPos = scrollPos + pageInc;
							}
							getParent()->handleMessage( aMSG_SCROLLTO, newScrollPos );
							SetScrollPos( newScrollPos );
						}
					}
					
				}
			}
			else
				buttons[2]->press( 0 );

		}
		else 
			buttons[2]->press( 0 );

		if ( userInput->leftMouseReleased() )
			lastX = 0;
		
	
	aObject::update();
}

int ScrollX::handleMessage( unsigned long message, unsigned long who )
{
	switch (who )
	{
		case aMSG_SCROLLUP:
			SetScrollPos( scrollPos - scrollInc );
			break;

		case aMSG_SCROLLDOWN:
			SetScrollPos( scrollPos + scrollInc );
			break;
	}

	return getParent()->handleMessage( who, who );
}

void ScrollX::ResizeAreas(void)
{
	float range, position;

	if (scrollMax == 0)
		return;

	range = width() - buttons[0]->width() - buttons[1]->width() - buttons[2]->width() - 4.f;	// one scrollwidth for buttons, one for tab. 2 for lines at either end.
	position = range * scrollPos / scrollMax;	//	center of scroll tab;

	buttons[2]->moveTo( globalX() + position + buttons[0]->width() + 2, globalY() + 1);

}

void ScrollX::Enable( bool enable )
{
	buttons[2]->disable( !enable );
	buttons[0]->disable( !enable );
	buttons[1]->disable( !enable );
}


void HotKeyListItem::init()
{
	if ( s_item )
		return;

	s_item = new HotKeyListItem();
	FitIniFile file;
	FullPathFileName path;
	path.init( artPath, "mcl_options_combobox1", ".fit" );
	if ( NO_ERR != file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;	
	}

	s_item->description.init( &file, "Text0" );
	s_item->text.init( &file, "Text1" );

	s_item->animations[0].init( &file, "Animation0" );
	s_item->animations[1].init( &file, "Animation1" );
	s_item->animations[2].init( &file, "Animation2" );

	s_item->rects[0].init( &file, "Rect0" );
	s_item->rects[1].init( &file, "Rect1" );
}
void HotKeyListItem::render()
{


	aAnimGroup::STATE curState = (aAnimGroup::STATE)getState();

	for ( int i = 0; i < 3; i++ )
	{
		animations[i].setState( curState );
		animations[i].update();
	}
	text.setColor( animations[1].getCurrentColor( curState ) );
	description.setColor( animations[0].getCurrentColor( curState ) );
	rects[1].setColor( animations[2].getCurrentColor( curState ) );
	aObject::render();
}

void HotKeyListItem::update()
{

}

void HotKeyListItem::setDescription( const char* pText )
{
	description.setText( pText );
}
void HotKeyListItem::setKey( const char* pText )
{
	text.setText( pText );
}
HotKeyListItem::~HotKeyListItem() 
{
	removeAllChildren( 0 );
}
HotKeyListItem::HotKeyListItem( )
{
	if ( s_item )
	{
		description = s_item->description;
		text = s_item->text;
		for ( int i = 0; i < 3; i++ )
			animations[i] = s_item->animations[i];

		rects[0] = s_item->rects[0];
		rects[1] = s_item->rects[1];
		aObject::init( 0, 0, rects[1].right(), rects[0].bottom()+1 );

		addChild( &rects[1] );
		addChild( &description );
		addChild( &text );
		addChild( &rects[0] );


	}
}


