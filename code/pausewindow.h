#ifndef PAUSEWINDOW_H
#define PAUSEWINDOW_H
/*************************************************************************************************\
PauseWindow.h			: Interface for the PauseWindow component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************
class ControlButton;
struct ButtonData;
class StaticInfo;
class FitIniFile;

#include"utilities.h"
#include "questionbox.h"

#ifndef AFONT_H
#include"afont.h"
#endif

/**************************************************************************************************
CLASS DESCRIPTION
PauseWindow:
**************************************************************************************************/
struct MoveInfo
{
	float time; // in seconds
	float position; // x pixels
};


class PauseWindow
{
	public:
		
		PauseWindow();
		~PauseWindow();

		void update();
		void render();

		void init( FitIniFile& file );

		void handleClick( int ID );

		bool inRect( int mouseX, int mouseY );

		void begin(){ currentTime = 0.f; }
		void end();
		void begin(bool objectivesOn);

		enum PAUSEBUTTONS
		{
			OBJECTIVES = 0,
			SAVE = 1,
			LOAD = 2,
			OPTIONS = 3,
			RESTART = 4,
			EXIT = 5,
			RETURN = 6
		};

	private:

		ControlButton* buttons;
		ButtonData* buttonData;
		long		buttonCount;
		StaticInfo* statics;
		long		staticCount;
		GUI_RECT	backgrounds[2];

		float		finalReference;
		float		currentPos;
		float		currentTime;

		aFont	font;
		aFont	headerFont;

		bool objectivesAlreadyOn;

		static MoveInfo moveInfo[8];

		QuestionBox	quitBox;
		QuestionBox	abortBox;

		// F15: the host's Kick Player (on the Quick Save button, unused in
		// multiplayer); one confirmation per player in turn
		QuestionBox	kickBox;
		long		kickTarget;
		long		saveTextID;
		long		saveHelpHeader;
		long		saveHelpText;
		long		nextKickTarget( long after ) const;
		bool		promptKick( long after );

		// the buttons' original rows, for the multiplayer layout
		enum { kMaxButtons = 16 };
		float		slotY[kMaxButtons];
		bool		slotsKnown;
		void		layoutButtons();

};


//*************************************************************************************************
#endif  // end of file ( PauseWindow.h )
