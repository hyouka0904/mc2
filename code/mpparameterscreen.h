#ifndef MPPARAMETERSCREEN_H
#define MPPARAMETERSCREEN_H
/*************************************************************************************************\
MPParameterScreen.h			: Interface for the MPParameterScreen component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************

#ifndef LOGISTICSSCREEN_H
#include"logisticsscreen.h"
#endif

#include"asystem.h"
#include"alistbox.h"
#include"attributemeter.h"
#include"simplecamera.h"
#include"elist.h"
#include"multplyr.h"
#include"mploadmap.h"
#include "mptutorial.h"
#include <string>
namespace coop { struct RunState; }

#ifndef AANIM_H
#include"aanim.h"
#endif

struct _MC2Player;



class aStyle2TextListItem : public aTextListItem
{
public:
	aStyle2TextListItem() { hasAnimation = false; normalColor = 0xff808080; }
	virtual long	init( FitIniFile* file, const char* blockName );
	virtual void		render();

protected:
	bool hasAnimation;
	aAnimGroup animGroup;
	int normalColor;
	

};

class aPlayerParams : public aObject
{
public:
	aPlayerParams();
	~aPlayerParams();
	aPlayerParams& operator=( const aPlayerParams& src );

	virtual long		init(long xPos, long yPos, long w, long h);
	void				init( FitIniFile* file, const char* blockName );

	virtual void		destroy();
	virtual void		render();
	virtual void		update();
	virtual int			handleMessage( unsigned long message, unsigned long who );
	virtual void		move( float offsetX, float offsetY );

	void				setData(const _MC2Player* data);

	bool				hasFocus( );

	bool				isSelected() { return bHasFocus; }

	int					getCommanderID( ) const { return commanderID; }

	void				disableReadyButton();



protected:
	aAnimButton		CBillsSpinnerUpButton;
	aAnimButton		CBillsSpinnerDownButton;
	aAnimButton		ReadyButton;

	aObject*			statics;
	aRect*				rects;
	long				rectCount;
	long				staticCount;

	aText*				textObjects;
	long				textCount;

	aDropList				teamNumberDropList;
	aDropList				factionDropList;

	aStyle2TextListItem		templateItem;

	EString					insigniaName;
	aEdit					edit;

	bool					bHasFocus;
	long					commanderID;
	bool					bAway;

	friend class MPParameterScreen;
};

class CListOfDropListPointers : public EList<aDropList *, aDropList *> {};

class CFocusManager
{
public:
	enum control_species_data_type
	{
		CS_NONE,
		CS_DROPLIST
	};

	CFocusManager();
	void clear();
	void *registerDropList(aDropList &DropList);
	void unregisterDropList(aDropList &DropList);
	void update();
	bool somebodyHasTheFocus(); /*this is distinct from the keyboard input focus*/
	aObject *pControlThatHasTheFocus();

private:
	control_species_data_type speciesOfTheControlWhichHasTheFocus;
	aDropList *pDropListThatHasTheFocus;
	CListOfDropListPointers listOfDropListPointers;
};


class MPParameterScreen : public LogisticsScreen
{
public:
	
	MPParameterScreen();
	virtual ~MPParameterScreen();
	
	void				init(FitIniFile* file);
	virtual void		begin();
	virtual void		end();
 	virtual void		render( int xOffset, int yOffset );
	virtual void		render();
	virtual void		update();
	virtual int			handleMessage( unsigned long, unsigned long );
	
	static void			resetCheckBoxes();

	void				setHostLeftDlg( const char* playerName);

	static GUID			getGUIDFromFile( const char* fileName );

	static void			initializeMap( const char* fileName );

	static MPParameterScreen* s_instance;


private:
	int indexOfButtonWithID(int id);
	
	int					chatToSend;

	void				setMission( const char* fileName, bool resetData = 1 );
	void				setMissionClientOnly( const char* pNewMapName );
	void				checkVersionClientOnly( const char* pNewMapName );




	aPlayerParams	playerParameters[MAX_MC_PLAYERS];
	long			playerCount;

	MPLoadMap		mpLoadMap;
	LogisticsMapInfoDialog mapInfoDlg;
	bool			bLoading;
	bool			bShowNoMapDlg;
	bool			bErrorDlg;
	bool			bBootDlg;
	bool			bDisconnectDlg;
	EString			mapName;
	long			bootPlayerID;

	bool			bMapInfoDlg;

	float			delayTime;

	bool			bHostLeftDlg;
	bool			bWaitingToStart;

    aAnimButton prepareButton;
    aFont lobbyActionFont;
    aFont hoverLabelFont;
    ModeTutorial tutorial;     // M2 S6: new modes only
    bool hasPreparation = false;
    unsigned long roomSerial = 0;  // MultiPlayer::instanceSerial of the room above
    uint32_t preparationRevision = 0;
    int preparationBudget = 0;
    int preparationFaction = -1;
    int preparationTeam = -1;
    bool preparedOk = false;     // the last preparation passed the room rules
    aAnimButton awayButton;
    aButton fogButton;		// M4 G9: fog of war on an original map (the original game's rooms only)
    aText fogLabel;

public:
    void completePreparation();
    void cancelPreparation();
    void followBudget();
private:
    void renderLobbyAction(aButton& button, int labelId, int xOffset, int yOffset);
    void renderHoverLabel();
    // F13: the room's game mode, a list in the map-name row (host picks,
    // the others see it). Picking a mode loads its first map.
    void renderModeSelector();
    bool updateModeSelector();   // true: the click was the selector's
    long currentModeKey();
    GUI_RECT modeBoxRect();
    GUI_RECT modeListRect(const GUI_RECT& box);
    bool modeListOpen = false;
    long modeCount = -1;         // -1: not read yet
    long modeKeys[16];
    char modeMaps[16][64];
    long modeBoxWidth = 0;       // the widest mode name
    bool modeSwallowRelease = false; // the click's release is ours too
    char modeKeyMap[64] = "";   // the map currentModeKey() last read
    long modeKeyCached = 0;
    void renderTeamDrops(int playerCount);
    // M2 S2: a teammate's 'Mech, read only (click its name in the drops)
    struct DropHit { GUI_RECT rect; long commander; int mech; };
    DropHit dropHits[48] = {};
    int dropHitCount = 0;
    long viewCommander = -1;
    int viewMech = -1;
    void renderLoadoutView();
    bool updateLoadoutView();       // true: the view took the input
    // M6: a roguelike room's run: level, curses, the last run and, when one
    // is due, the three curses the host picks from.
    int renderRunPanel(int y, int left, int right);
    bool updateRunPanel();       // true: the click picked a curse
    GUI_RECT runOfferRect[3] = {};
    // R5: the mod shop and the local drop's 'Mechs to fit mods on
    int renderModPanel(int y, int left, int right, const coop::RunState& run);
    bool updateModPanel();
    GUI_RECT modOfferRect[3] = {};
    GUI_RECT modMechRect[12] = {};
    int modChosen = -1;
    GUI_RECT rerollRect = {};       // R3: reroll my shop
    std::string preparationShop;    // R3: the shop the preparation was made with
    bool prepareLoadout();
    bool preparationValid();
    bool preparationCurrent();
    // Ready shows only while the player is in the room, back from a valid
    // preparation and not away.
    void setPresent(bool present);
    void toggleAway();
    bool canStartGame();

	

};



//*************************************************************************************************
#endif  // end of file ( MPParameterScreen.h )
