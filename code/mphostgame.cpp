#define MPHOSTGAME_CPP
/*************************************************************************************************\
MPHostGame.cpp			: Implementation of the MPHostGame component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include"mphostgame.h"
#include"prefs.h"
#include"inifile.h"
#include"userinput.h"
#include "../res/resource.h"
#include"multplyr.h"

#ifndef GAMESOUND_H
#include"gamesound.h"
#endif

#define CHECK_BUTTON 200


static const int FIRST_BUTTON_ID = 1000010;

extern CPrefs prefs;


MPHostGame::MPHostGame()
{
	bDone = 0;

	status = RUNNING;
}

MPHostGame::~MPHostGame()
{
}

int MPHostGame::indexOfButtonWithID(int id)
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

void MPHostGame::init()
{
	FullPathFileName path;
	FitIniFile file;
	path.init( artPath, "mcl_mp_hostgamedialog", ".fit" );

	if ( NO_ERR != file.open( path ) )
	{
		char error[256];
		sprintf( error, "couldn't open file %s", (const char*)path );
		Assert( 0, 0, error );
		return;		
	}

	LogisticsScreen::init( file, "Static", "Text", "Rect", "Button" );

	file.seekBlock( "InAnim" );
	enterAnim.init( &file, "" );
	file.seekBlock( "OutAnim" );
	exitAnim.init( &file, "" );


	if ( buttonCount )
	{
		for ( int i = 0; i < buttonCount; i++ )
		{
			buttons[i].setMessageOnRelease();
			if (buttons[i].getID() == 0)
			{
				buttons[i].setID(FIRST_BUTTON_ID + i);
			}
		}
	}

	// 24 characters: the widest name still fits the room screen title and the room list column
	edits[0].limitEntry( MAXLEN_SESSION_NAME - 1 );

	edits[0].allowIME( false );



}

void MPHostGame::begin()
{
	status = RUNNING;
	LogisticsDialog::begin();
}


void MPHostGame::end()
{

	LogisticsDialog::end();
}

void MPHostGame::render(int xOffset, int yOffset )
{
	LogisticsDialog::render();

	if ((0 == xOffset) && (0 == yOffset) && enterAnim.isDone() && !exitAnim.isAnimating() )
	{

		for ( int i = 0; i < staticCount; i++ )
		{
			statics[i].render(); // need to cover up droplist overflow...
		}
	}

	errorBox.render();

	
}

void MPHostGame::render()
{
	render(0, 0);
}

int	MPHostGame::handleMessage( unsigned long message, unsigned long who)
{
	status = who;
	exitAnim.begin();
	enterAnim.end();

	if ( status == YES )
	{
		EString tmp;
		edits[0].getEntry(tmp);
		MPlayer->setMode(MULTIPLAYER_MODE_PARAMETERS);
		if ( !MPlayer->hostSession ((char*)(const char*)tmp, &prefs.playerName[0][0], 8) )
		{
			MPlayer->setMode(MULTIPLAYER_MODE_NONE);
			// need to pop dlg here
			errorBox.tell( IDS_ERROR_NOT_CONNECTED );
			errorBox.setFont( IDS_MP_CONNECT_ERROR_NO_CONNECTION_FONT );
		}

	}


	return 0;

}

bool MPHostGame::isDone()
{
	return bDone;
}

void MPHostGame::update()
{
	if ( errorBox.isOpen() )
	{
		if ( errorBox.update() )
			status = NO;
		return;
	}
	LogisticsDialog::update();

 
	helpTextID = 0;
	helpTextHeaderID = 0;

	EString tmp;
	edits[0].getEntry(tmp);

	long len = tmp.Length();


	if ( len >= 1)
	{
		getButton( YES )->disable( false );
	}
	else
		getButton( YES )->disable( true );



}

//////////////////////////////////////////////



//*************************************************************************************************
// end of file ( MPHostGame.cpp )
