// SPDX-License-Identifier: GPL-3.0-only
#include "questionbox.h"
#include "logisticsdialog.h"

const QuestionBox* QuestionBox::s_shown[2] = { nullptr, nullptr };

LogisticsDialog& QuestionBox::dialog() const
{
	if ( m_two )
		return *LogisticsOKDialog::instance();
	return *LogisticsOneButtonDialog::instance();
}

void QuestionBox::open( bool twoButtons )
{
	m_two = twoButtons;
	m_open = true;
	s_shown[m_two] = this;
	m_answered = m_yes = false;
	dialog().setFont( IDS_DIALOG_TEXT_FONT );
	dialog().begin();
}

void QuestionBox::ask( int text, int no, int yes )
{
	LogisticsOKDialog::instance()->setText( text, no, yes );
	open( true );
}

void QuestionBox::ask( const char* text, int no, int yes )
{
	ask( IDS_DIALOG_OK, no, yes );
	setText( text );
}

void QuestionBox::tell( int text, int button )
{
	LogisticsOneButtonDialog::instance()->setText( text, button, button );
	open( false );
}

void QuestionBox::tell( const char* text, int button )
{
	tell( IDS_DIALOG_OK, button );
	setText( text );
}

void QuestionBox::setText( const char* text )
{
	dialog().textObjects[0].setText( text );
}

void QuestionBox::setFont( int font )
{
	dialog().setFont( font );
}

void QuestionBox::render() const
{
	if ( isOpen() )
		dialog().render();
}

bool QuestionBox::update()
{
	dialog().update();
	m_answered = dialog().getStatus() != LogisticsScreen::RUNNING;
	m_yes = dialog().getStatus() == LogisticsScreen::YES;
	if ( !dialog().isDone() )
		return false;
	m_open = false;
	return true;
}

void QuestionBox::leave()
{
	dialog().end();
}
