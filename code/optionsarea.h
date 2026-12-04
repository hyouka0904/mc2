#ifndef OPTIONSAREA_H
#define OPTIONSAREA_H
/*************************************************************************************************\
OptionsArea.h			: Interface for the OptionsArea component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************
#ifndef LOGISTICSSCREEN_H
#include"logisticsscreen.h"
#endif

#ifndef SIMPLECAMERA_H
#include"simplecamera.h"
#endif

#include"alistbox.h"
#include"attributemeter.h"
#include "gos_language.h"
#include <string>
#include <vector>

class aButton;

class CPrefs;


class OptionsXScreen : public LogisticsScreen
{
public:
	
	OptionsXScreen();
	virtual ~OptionsXScreen();
	
	void init(FitIniFile* file);
	bool isDone();
	virtual void render();
	virtual void update();
	virtual int			handleMessage( unsigned long, unsigned long );

	void updateOptions(); // put into inventory

	bool				bDone;


private:

	int indexOfButtonWithID(int id);

	LogisticsScreen*		tabAreas[4];
	int						curTab;
	bool			bShowWarning;
	bool			bOfferRestart;


};

class ScrollX : public aObject
{
public:

	ScrollX();
	long	init(aButton* pLeft, aButton* pRight, aButton* pTab );
	virtual void	update();

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	void			SetScrollMax(float newMax);
	void			SetScrollPos(float newPos);
	float			GetScrollMax(void){return scrollMax;};
	float			GetScrollPos(void){return scrollPos;};
    // sebi unused
	//long			SetSrollInc( long newInc ){ scrollInc = (float)newInc; } // amount you move for one arrow click
	//long			SetScrollPage(long newInc){ pageInc = (float)newInc;} // amount you move if you click on the bar itself
	void			ScrollUp(void);
	void			ScrollPageUp(void);
	void			ScrollDown(void);
	void			ScrollPageDown(void);
	void			SetScroll( long newScrollPos );	
	void			Enable( bool enable );

private:

	void ResizeAreas();

	 
	aButton*		buttons[3];
	float			scrollMax;
	float			scrollPos;
	float			scrollInc;
	float			pageInc;

	long			lastX;

};

class OptionsGraphics : public LogisticsScreen
{

public:

    typedef struct 
    {
    	int xRes;
    	int yRes;
    	int bitDepth;
    } ResModes;

    OptionsGraphics();

	void init(long xOffset, long yOffset);
	virtual void render();
	virtual void update();
	virtual void begin();
	virtual void end();
	void reset( const CPrefs& newPrefs);

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

private:
	aDropList		resolutionList;
	aDropList		cardList;
	bool			bExpanded = false;

    int             findResolution( int xRes, int yRes ) const;
    ResModes        *resolutionModes;
    char            **resolutionModesStr;
    int             numResolutionModes;

};

class OptionsAudio : public LogisticsScreen
{
	public:
		void init(long xOffset, long yOffset);
		virtual void render();
		virtual void update();
		virtual void begin();
		virtual void end();
		void reset(const CPrefs& newPrefs);

		virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	private:

		ScrollX		scrollBars[5];

};

class OptionsHotKeys : public LogisticsScreen
{

public:
		void init(long xOffset, long yOffset);
		virtual void render();
		virtual void update();
		virtual void begin();
		virtual void end();
		void reset(bool bUseOld);

		virtual int		handleMessage( unsigned long message, unsigned long fromWho );

private:

	static void makeKeyString( long hotKey, char* buffer );
	static int makeInputKeyString( long& hotKey, char* buffer );


	aListBox		hotKeyList;
	bool			bShowDlg;
	long			curHotKey;
};

class OptionsGamePlay : public LogisticsScreen
{
public:
	void init(long xOffset, long yOffset);
	virtual void render();
	virtual void update();
	virtual void begin();
	virtual void end();
	void reset(const CPrefs& newPrefs);

	virtual int		handleMessage( unsigned long message, unsigned long fromWho );

	void resetCamera();
	bool languagePreferenceChanged();
	const std::string& selectedLanguage();

	private:

	SimpleCamera	camera;
	// "Receive test versions": a copy of the unlimited ammo check box, one
	// row below the mouse control one (the layout file has no third box)
	aAnimButton		testVersions;
	float			testVersionsDY;
	// installed languages (gos_language.h); a text button cycles through them
	std::vector<gos_LanguageInfo> languages;
	size_t			languageIndex = 0;
	size_t			initialLanguageIndex = 0;
	bool			showLanguageOption = false;
	void languageButtonRect( GUI_RECT& rect );
	bool languageButtonText( char* text, size_t size );
	void			placeGameplayOptions();
	// Update button under the test versions box: always there while the box
	// is ticked or a newer version is known (the main menu notice can be
	// dismissed with "Later")
	aFont			updateFont;
	bool			appliedTestChannel = false;
	bool			updateButtonVisible();
	void			updateButtonRect( GUI_RECT& rect );
	bool			updateButtonText( char* text, size_t size ); // true: clickable
	void			updateButtonClicked();
	void			renderUpdateButton();
	// "Back to stable" beside the test versions box while a test version runs;
	// once the check offers that release its download starts by itself
	bool			stableButtonVisible();
	void			stableButtonRect( GUI_RECT& rect );
	bool			stableDownloadPending = false;
	void			renderTextButton( const GUI_RECT& r, const char* text, bool clickable );
};

class HotKeyListItem : public aListItem
{
public:

	static void init();
	virtual void render();
	virtual void update();
	
	void setDescription( const char* pText );
	void setKey( const char* pText );

	HotKeyListItem( );
	~HotKeyListItem();

	void	setHotKey( long lNew ){ hotKey = lNew; }
	void	setCommand( long lCommand ) { command = lCommand; }

	long	getCommand() const { return command; }
	long	getHotKey() const { return hotKey; }

private:

	aText		description;
	aText		text;
	aAnimGroup	animations[3];
	aRect		rects[2];
	long		hotKey;
	long		command;

	static		HotKeyListItem* s_item;
	
};





//*************************************************************************************************
#endif  // end of file ( OptionsArea.h )
