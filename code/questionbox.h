// SPDX-License-Identifier: GPL-3.0-only
// The box over a screen that asks the player something (two buttons) or tells
// them something (one button). A screen has one QuestionBox per question:
//
//	quitBox.ask( IDS_DIALOG_QUIT_PROMPT );		// opens it
//	quitBox.render();							// nothing while it is closed
//	if ( quitBox.isOpen() ) {
//		if ( quitBox.update() && quitBox.yes() )	// true once: answered, and off the screen
//			...
//		return;									// the screen below gets no input
//	}
//
// The game has one picture of each kind: opening a box closes the other one
// of its kind.
#pragma once

#include "../res/resource.h"

class LogisticsDialog;

class QuestionBox {
public:
	// `no` is the left button; Escape and a click outside the box say no too.
	void ask( int text, int no = IDS_DIALOG_NO, int yes = IDS_DIALOG_YES );
	void ask( const char* text, int no = IDS_DIALOG_NO, int yes = IDS_DIALOG_YES );
	void tell( int text, int button = IDS_DIALOG_OK );
	void tell( const char* text, int button = IDS_DIALOG_OK );

	// While it is open: another text, or a font (an IDS_*_FONT) for this one.
	void setText( const char* text );
	void setFont( int font );

	bool isOpen() const { return m_open && (s_shown[m_two] == this); }
	void render() const;
	// Moves the box; true once, when it has been answered and has left.
	bool update();
	// The answer; answered() and yes() hold as soon as a button is pressed.
	bool answered() const { return m_answered; }
	bool yes() const { return m_yes; }
	// Sends the box away without an answer: update() goes on until it has left.
	void leave();
	// Gone at once.
	void close() { m_open = false; }

private:
	LogisticsDialog& dialog() const;
	void open( bool twoButtons );

	bool	m_open = false;
	bool	m_two = false;
	bool	m_answered = false;
	bool	m_yes = false;

	static const QuestionBox* s_shown[2];	// told something, asked something; compared only
};
