#ifndef MAINMENU_H
#define MAINMENU_H

#include <string>
#include "questionbox.h"
/*************************************************************************************************\
MainMenu.h			: Interface for the MainMenu component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#ifndef LOGISTICSSCREEN_H
#include"logisticsscreen.h"
#endif

#ifndef AANIM_H
#include"aanim.h"
#endif

#ifndef MPLOADMAP_H
#include"mploadmap.h"
#endif

#ifndef MC2movie_H
#include"mc2movie.h"
#endif


class OptionsScreenWrapper;
class Mechlopedia;
//*************************************************************************************************

/**************************************************************************************************
CLASS DESCRIPTION
MainMenu:
**************************************************************************************************/
class SplashIntro : public LogisticsScreen
{
public:

	SplashIntro(){}
	virtual ~SplashIntro(){}

	void init();

};


class MainMenu: public LogisticsScreen
{
	public:

		MainMenu();
		virtual ~MainMenu();


		int init( FitIniFile& file );

		virtual void begin();
		virtual void end();
		virtual void update();
		virtual void render();

		void setHostLeftDlg( const char* playerName );
		// F14: offer to go back to a running LAN game (lost: the connection
		// just dropped; otherwise the game started with a rejoin ticket)
		void showRejoinDialog( bool lost );

		void setDrawBackground( bool bDrawBackground );

		virtual int	handleMessage( unsigned long, unsigned long );
		

		static	bool	bDrawMechlopedia;

	private:

		MainMenu& operator=( const MainMenu& ainMenu );
		MainMenu( const MainMenu& src );



		bool	bDrawBackground;

		LogisticsScreen	background;

		QuestionBox	quitBox;
		bool	bOptions;
		bool	bSave;
		bool	bLoad;
		bool	bLoadSingle;
		bool	bLoadCampaign;
		QuestionBox	disconnectBox;		// leave the LAN game first? then endResult's button again
		bool	bLegal;

		long	tuneId;			//What music should I play here!
		bool	musicStarted;	//Should I restart the tune?

		long	endResult;

		aAnimation	beginAnim;
		aAnimation	endAnim;

		OptionsScreenWrapper*	optionsScreenWrapper;
		Mechlopedia*			mechlopedia;
		SplashIntro				intro;
		bool					introOver;
		MPLoadMap				singleLoadDlg;
		QuestionBox				hostLeftBox;

		// F14: going back to a running LAN game
		QuestionBox				rejoinBox;
		enum { REJOIN_ASK, REJOIN_CONNECTING, REJOIN_FAILED } rejoinStep;	// what rejoinBox shows
		bool					rejoinAttempting;		// a join is under way
		double					rejoinUntil;			// give up then
		double					rejoinNextTry;
		long					rejoinShownSeconds;
		void					updateRejoinDialog();
		void					rejoinFailed();

		// New version notice (bottom left) and its dialogs
		enum { UPDATE_DLG_AVAILABLE = 1, UPDATE_DLG_INSTALL, UPDATE_DLG_FAILED };
		QuestionBox				updateBox;
		long					updateQuestion;			// UPDATE_DLG_*: what updateBox shows
		bool					bUpdateNoticeHidden;	// for this session
		bool					bUpdateResultShown;		// the download's end was announced
		bool					bUpdateSizeShown;		// the open prompt shows the download size
		bool					bUpdateLater;			// "Later" this session
		std::string				updateFailure;
		bool					updateNoticeVisible();
		void					updateNoticeRect( GUI_RECT& rect );
		void					showUpdateDialog( long kind );
		void					availablePromptText( char* text, size_t size );

		MC2MoviePtr			introMovie;
			
		

};


//*************************************************************************************************
#endif  // end of file ( MainMenu.h )
