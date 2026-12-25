//***************************************************************************
//
//	Multplyr.h -- Defs for Multiplayer routines
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef MULTPLYR_H
#define MULTPLYR_H

//***************************************************************************

//--------------
// Include Files

#ifndef MCLIB_H
#include"mclib.h"
#endif

#ifndef DMULTPLYR_H
#include"dmultplyr.h"
#endif

#ifndef DMOVER_H
#include"dmover.h"
#endif

#ifndef DWARRIOR_H
#include"dwarrior.h"
#endif

#ifndef DTURRET_H
#include"dturret.h"
#endif

#ifndef DTACORDR_H
#include"dtacordr.h"
#endif

#ifndef DGAMEOBJ_H
#include"dgameobj.h"
#endif

#ifndef DBLDNG_H
#include"dbldng.h"
#endif

//#ifndef DUNIT_H
//#include<dunit.h>
//#endif

#ifndef UNITDESG_H
#include"unitdesg.h"
#endif

#ifndef DGROUP_H
#include"dgroup.h"
#endif

//#ifndef FICOMMONNETWORK_H
//#include<ficommonnetwork.h>
//#endif

//#ifndef SESSIONMANAGER_H
//#include<sessionmanager.h>
//#endif

#include"platform_windows.h"
//#include<stdio.h>

//***************************************************************************
// Network id of a player: 0 = nobody / everyone, 1 = the host, 2+n = the
// client on host peer slot n. The same id is used on every machine. It is a
// fixed 4-byte integer so the structures below have the same layout on
// Windows, Linux and macOS (the messages are sent as raw packed bytes).
typedef unsigned int NETPLAYER;

enum NETMESSAGETYPE
{
	NMT_MESSAGE,		// a network message
	NMT_ADDPLAYER,		// a new player
	NMT_DELPLAYER,		// a player has left
	NMT_TERMSESSION,	// the session has been terminated
	NMT_HOSTMIGRATE,	// the host has migrated
};

//========================================================================
// NETMESSAGE
//========================================================================
class NETMESSAGE
{
public:
	NETMESSAGETYPE	m_Type;			// 0==network message
	NETPLAYER		m_pPlayer;		// player message is to, or who it's from
	DWORD			m_dwFlags;		// priority, guaranteed, etc.
	DWORD			m_dwInfo;		// additional message info
	DWORD			m_dwTimeStamp;
	void *			m_pData;
	int				m_size;
};

#define	SERVER_HANDLES_ALL_WEAPONHITS	TRUE

#define	MAX_MC_PLAYERS					8
#define	MAX_TEAMS						8
#define	MAX_LOCAL_MOVERS				MAX_MOVERGROUP_COUNT	// 16
#define	MAX_MULTIPLAYER_MOVERS			255	// net roster index 0..254 (8 bits in chunks); 255 = none
#define	MAX_MULTIPLAYER_MECHS_IN_LOGISTICS		36

#define	MAX_MULTIPLAYER_TURRETS			128
#define	MAX_WEAPONHIT_CHUNKS			1024
#define	MAX_WORLD_CHUNKS				1024
#define MAX_STORED_CHATS				16
#define MAX_CHAT_LENGTH					128

#define	MCGROUP_SERVER					0xFFFFFFFF
#define	MCGROUP_ALLPLAYERS				0xFFFFFFFE
#define	MCGROUP_INNERSPHERE				0xFFFFFFFD
#define	MCGROUP_CLAN					0xFFFFFFFC

#define	MPLAYER_NO_ERR					0
#define	MPLAYER_ERR_HOST_NOT_FOUND		-1
#define	MPLAYER_ERR_NO_CONNECTION		-2
#define	MPLAYER_ERR_SESSION_IN_PROGRESS	-3
#define	MPLAYER_ERR_SESSION_LOCKED		-4
#define	MPLAYER_ERR_SESSION_NOT_FOUND	-5
#define	MPLAYER_ERR_NOT_SCANNING		-6
#define	MPLAYER_ERR_BAD_VERSION			-7
#define	MPLAYER_ERR_SESSION_FULL		-8

typedef enum {
	BASECOLOR_PREFERENCE,
	BASECOLOR_SELF,
	BASECOLOR_TEAM
} BaseColorType;

typedef enum {
	MULTIPLAYER_MODE_NONE,
	MULTIPLAYER_MODE_BROWSER,
	MULTIPLAYER_MODE_PARAMETERS,
	MULTIPLAYER_MODE_LOGISTICS,
	MULTIPLAYER_MODE_LOADING,
	MULTIPLAYER_MODE_MISSION,
	MULTIPLAYER_MODE_RESULTS
} MultiplayerMode;

typedef enum {
	MISSION_TYPE_ELIMINATION,
	MISSION_TYPE_KING_OF_THE_HILL,
	MISSION_TYPE_CAPTURE_BASE,
	MISSION_TYPE_TERRITORIES,
	MISSION_TYPE_LAST_MAN_STANDING,
	MISSION_TYPE_LAST_MAN_ON_THE_HILL,
	MISSION_TYPE_OTHER,
	NUM_MISSION_TYPES
} MissionType;

enum {
	GO_SESSION_SCREEN = 1
};

enum {
	MCMSG_GENERIC,
	MCMSG_CHAT,
	MCMSG_NEW_SERVER,
	MCMSG_PLAYER_CID,
	MCMSG_PLAYER_UPDATE,
	MCMSG_MISSION_SETTINGS_UPDATE,
	MCMSG_PLAYER_INFO,
	MCMSG_PLAYER_CHECK_IN,
	MCMSG_PLAYER_SETUP,
	MCMSG_PLAYER_INSIGNIA,
	MCMSG_MISSION_SETUP,
	MCMSG_PLAYER_CHECK_IN_RECEIPT,
	MCMSG_MOVERS_SETUP,					//not used?
	MCMSG_START_PLANNING,				//not used?
	MCMSG_START_MISSION,
	MCMSG_END_MISSION,
	MCMSG_LEAVE_SESSION,
	MCMSG_PLAYER_ORDER,
	MCMSG_HOLD_POSITION,
	MCMSG_PLAYER_MOVERGROUP,
	MCMSG_PLAYER_ARTILLERY,
	MCMSG_MOVER_UPDATE,
	MCMSG_TURRET_UPDATE,
	MCMSG_MOVER_WEAPONFIRE_UPDATE,
	MCMSG_TURRET_WEAPONFIRE_UPDATE,
	MCMSG_MOVER_CRITICAL_UPDATE,
	MCMSG_WEAPONHIT_UPDATE,
	MCMSG_WORLD_UPDATE,
	MCMSG_DEPLOY_FORCE,
	MCMSG_REMOVE_FORCE,
	MCMSG_PREPARE_MISSION,
	MCMSG_READY_FOR_BATTLE,
	MCMSG_FILE_INQUIRY,
	MCMSG_FILE_REPORT,
	MCMSG_LOAD_MISSION,
	MCMSG_START,
	MCMSG_JOIN_TEAM,
	MCMSG_SWITCH_SCREEN,
	MCMSG_RP_UPDATE,
	MCMSG_TECHBASE_CHANGE,
	MCMSG_SESSIONCHECKIN,
	MCMSG_REINFORCEMENT,
	MCMSG_UNUSED_PAUSE,					// was the network pause; multiplayer has no pause
	MCMSG_LOADOUT,						// new LAN modes: a player's preparation (NetLoadout)
	MCMSG_AMMO_UPDATE,					// new LAN modes: ammo of every unit (NetAmmoUpdate)
	MCMSG_COOP_RESULT,					// co-op maps: the results screen's lines (NetCoopResult)
	MCMSG_REJOIN,						// F14: a player back mid-mission (NetRejoin*)
	MCMSG_OBJECTIVES,					// new LAN modes: the host's objective states (NetObjectives)
	MCMSG_FOG,							// fog of war: rows of the explored grid (NetFogRows)
	MCMSG_RUN,							// roguelike modes: the host's run (NetRunState)
	MCMSG_RUN_MOD,						// roguelike modes: a player buys or fits a mod (NetRunMod)
	MCMSG_VERSUS,						// versus: the host's points and victory bars (NetVersus)
	MCMSG_RESUPPLY,						// new LAN modes: the host's supply crates and call cooldowns (NetResupply)
	MCMSG_RESUPPLY_CALL					// new LAN modes: a player calls in a supply drop (NetResupplyCall)
};

#define	MAXLEN_SESSION_NAME			25
#define	MAXLEN_MAP_NAME				25
#define	MAXLEN_MAP_DESC				32
#define	MAX_SESSIONS				512
#define	MAXLEN_PLAYER_NAME			25
#define	MAXLEN_UNIT_NAME			25
#define	MAXLEN_INSIGNIA_FILE		35
#define MAX_COLORS					32

typedef struct _MC2Session {
	char			name[MAXLEN_SESSION_NAME];
	char			maxPlayers;
	char			numPlayers;
	char			map[MAXLEN_MAP_NAME];
	int			ping;
	bool			locked;
	bool			inProgress;
	bool			cancelled;
	char			versionStamp[15];
	GUID			handle;
	char			address[16];	// host IPv4 address (LAN scan / direct IP)
	char			gameVersion[24];	// host's game version ("" from hosts before 0.2)
	bool			compatible;		// same network protocol and game data as ours
	bool			modsDiffer;		// the host's mods change the game differently than ours (game part)
	char			mods[96];		// the host's mods with a game part ("" = none)
	bool			modeKnown;		// the host sent its game mode (F13; not before MC2NET-14)
	char			gameMode;		// coop::GameMode
	char			missionType;	// the map's MissionType
} MC2Session;

// Why a room cannot be joined, for the error dialog: false when it can.
// *offerDownload is set when the host runs a newer release than this game
// (the text then asks whether to open the download page); with
// offerDownload NULL the text says where to download it instead.
bool MPDescribeIncompatibleSession (const MC2Session* session, char* text, int textLen, bool* offerDownload);
// Short text for the room list's map column ("VERSION 0.3.0"); false when compatible.
bool MPIncompatibleSessionLabel (const MC2Session* session, char* text, int textLen);
// Map column of a room whose host's mods change the game differently than
// ours (their game part): false when they match.
bool MPOtherModsSessionLabel (const MC2Session* session, char* text, int textLen);

#pragma pack(1)
typedef struct _MC2SessionData {
	char			map[MAXLEN_MAP_NAME];
	bool			locked;
	bool			inProgress;
	char			maxPlayers;
	char			numPlayers;
	char			versionStamp[15];
	bool			cancelled;
} MC2SessionData;
#pragma pack()

typedef struct _TeamInfo {
	DWORD id;
	DWORD team;
} TeamInfo;

typedef struct _MC2PlayerSlot {
	NETPLAYER		player;
	char			commanderID;
	char			name[MAXLEN_PLAYER_NAME];
} MC2PlayerSlot;

typedef struct _MC2Player {
	bool			checkedIn;
	NETPLAYER		player;
	char			commanderID;
	char			dropZone;
	char			name[MAXLEN_PLAYER_NAME];
	char			ipAddress[16];
	char			unitName[MAXLEN_UNIT_NAME];
	char			insigniaFile[MAXLEN_INSIGNIA_FILE];
	char			baseColor[3];
	char			stripeColor;
	char			teamSelected;
	char			team;
	unsigned int	teamSeniority;
	char			faction;
	int			cBills;
	int			resourcePointsAtStart;
	int			resourcePointsGained;
	int			resourcePoints;
	int			rank;
	bool			ready;
	bool			away;			// stepped away from the room (shown, blocks the start)
	uint32_t		preparedRevision;
	int				loadoutCost;
	int             score;
	int             kills;
	int             losses;
	int             mechKills;		// the kills that were BattleMechs (hold-Tab stats, results)
	bool			winner;
	bool			leftSession;
	bool			booted;
	uint32_t		modsHash;		// gos_ModsGameHash of this player's game (F9); must match the host's
} MC2Player;

// A roster slot that holds a connected player (not an empty slot).
inline bool IsHumanPlayer (const MC2Player& p) {
	return((p.commanderID > -1) && p.player);
}

// ...who has not left the session.
inline bool IsPresentPlayer (const MC2Player& p) {
	return(IsHumanPlayer(p) && !p.leftSession);
}

typedef struct _MissionSettings {
	char			map[MAXLEN_MAP_NAME];	// file name
	char			name[MAXLEN_MAP_DESC];	// displayNmae
	GUID			mapGuid;				// Insures maps are the same version!!
	char			url[256]; /// GLENN, you probably want this somewhere else....
	int			defaultCBills;
	uint32_t	preparationRevision;
	int			resourcePoints;
	float			timeLimit;
	bool			unlimitedAmmo;
	bool			variants;
	bool			allTech;
	bool			airStrike;
	bool			guardTower;
	bool			repairVehicle;
	bool			recoveryTeam;
	bool			sensorProbe;
	bool			scoutCopter;
	bool			mineLayer;
	bool			resourceBuilding;
	bool			resourceForMechs;
	char			missionType;
	char			maxTeams;
	char			maxPlayers;
	char			numPlayers;
	unsigned char	gameMode;		// coop::GameMode; 0 = the original game (M2 S1)
	int			dropWeight;
	bool			locked;
	bool			inProgress;
	bool			fogOfWar;		// M4 G9: the room's fog of war option (the original maps)
} MissionSettings;

// The M2+ modes (coop::GameMode other than MODE_CLASSIC). Everything new is
// gated on this; the original multiplayer game keeps its own rules.
inline bool IsNewGameMode (const MissionSettings& s) { return s.gameMode != 0; }
// Map types with a name (IDS_MP_LM_TYPE0..9); a host may send any number
const long kMissionTypeNames = 10;

typedef struct _CompressedMech {
	bool			lastMech;
	int			objNumber;
	char			commanderID;
	unsigned int	baseColor;
	unsigned int	highlightColor1;
	unsigned int	highlightColor2;
	char			pilotFile[50];
	char			mechFile[50];
	char			variantName[64];
	char			variantNum;
	float			pos[2];
	int			cBills;
	bool			designerMech;
	int			numComponents;
	unsigned char	components[50];
} CompressedMech;

// Messages are packed: a struct member such as MC2Player or MissionSettings
// sits at an odd offset, so copy it with memcpy (an assignment binds a
// reference to the misaligned member, which is undefined behaviour).
#pragma pack(1)

#pragma warning (disable : 4200)

//------------------------------------------------------------------------------------------

class WorldChunk {

	public:

		char				type;
		short				tileRC[2];
		long				objectId;
		long				objectBlockOrTrainNumber;
		long				objectVertexOrCarNumber;
		char				objectItemNumber;
		long				param1;
		long				param2;

		unsigned long		data;

	public:

		void* operator new (size_t mySize);

		void operator delete (void* us);
		
		void init (void) {
			type = -1;
			tileRC[0] = -1;
			tileRC[1] = -1;
			objectId = 0;
			objectBlockOrTrainNumber = 0;
			objectVertexOrCarNumber = 0;
			objectItemNumber = 0;
			param1 = 0;
			param2 = 0;
			data = 0;
		}

		void destroy (void) {
		}

		WorldChunk (void) {
			init();
		}

		~WorldChunk (void) {
			destroy();
		}

		void buildMissionScriptMessage (long messageCode,
										long messageParam);

		void buildArtillery (long artilleryType,
							 long teamId,
							 Stuff::Vector3D location,
							 long seconds);

		void buildMine (long tileR,
						long tileC,
						long teamId,
						long mineState,
						long explosionType);

		void buildTerrainFire (GameObjectPtr object,
							   long seconds);

		void buildPilotKillStat (long moverIndex,
								 long vehicleClass);

		void buildScore (long commanderID, long score);

		void buildKillLoss (long killerCID, long loserCID);

		void buildEndMission (void);

		void buildCaptureBuilding (BuildingPtr building, long newCommanderID);

		void pack (void);

		void unpack (void);

		bool equalTo (WorldChunkPtr chunk);
};


// The following messages are for multiplayer games and are sent when
// the user deploys a unit or drags it back to MechBay.
//------------------------------------------------------------------------------------------

/*
class MCMSG_DeployForce: public FIGuaranteedMessageHeader
{
	private:
		
	// Keep the constructor private because we don't want 
	// anyone to call it when there is an undefined size 
	// for the class.
	MCMSG_DeployForce();
	
	unsigned char dataFlags;

	enum 
	{
		PartTypeBit	= 0,
		TeamBit,
		VariantBits1,
		VariantBits2,
		LanceBits1,
		LanceBits2,
		SlotBits1,
		SlotBits2
	};

	enum 
	{
		PartTypeFlag = 1 << PartTypeBit,
		TeamFlag = 1 << TeamBit,
		VariantMask = 1 << VariantBits1 | 1 << VariantBits2,
		LanceMask = 1 << LanceBits1 | 1 << LanceBits2,
		SlotMask = 1 << SlotBits1 | 1 << SlotBits2
	};

	public:
		// data
		unsigned char partNameIndex;
		unsigned char pilotNameIndex[2];
		unsigned char inventoryCount; // Number of components
		unsigned short  componentIDs[];

		// member functions
		void Init()
		{
			FIGuaranteedMessageHeader::Init();
			SetType(MCMSG_DEPLOY_FORCE);
			dataFlags = 0;
			partNameIndex = 0;
			pilotNameIndex[0] = 255;
			pilotNameIndex[1] = 255;
			inventoryCount = 0;
		}

		// Teams:  InnerSphere is 0, Clan is 1
		void SetInnerSphere()
		{
			dataFlags &= ~TeamFlag;
		}

		void SetClan()
		{
			dataFlags |= TeamFlag;
		}

		void SetVehicle()
		{
			dataFlags &= ~PartTypeFlag;
		}

		void SetMech()
		{
			dataFlags |= PartTypeFlag;
		}

		
		void SetVariant(int variant)
		{
			if (variant > 3)
				return;
			dataFlags &= ~VariantMask; // erase old variant
			dataFlags |= (variant << VariantBits1); // set new
		}

		void SetLance(int lance)
		{
			if (lance > (LanceMask >> LanceBits1))
				return;

			dataFlags &= ~LanceMask;
			dataFlags |= (lance << LanceBits1);
		}

		void SetSlot(int slot)
		{
			if (slot > (SlotMask >> SlotBits1))
				return;

			dataFlags &= ~SlotMask;
			dataFlags |= (slot << SlotBits1);
		}


		int GetVariant()
		{
			return (dataFlags & VariantMask) >> VariantBits1;
		}

		int GetLance()
		{
			return (dataFlags & LanceMask) >> LanceBits1;
		}

		int GetSlot()
		{
			return (dataFlags & SlotMask) >> SlotBits1;
		}

		BOOL IsClan()
		{
			return (dataFlags & TeamFlag);
		}
		
		BOOL IsMech()
		{
			return (dataFlags & PartTypeFlag);
		}


};
*/

//---------------------------------------------------------------------------

/*
class MCMSG_JoinTeam:public FIGuaranteedMessageHeader
{
	public:
		void Init()
		{
			FIGuaranteedMessageHeader::Init();
			SetType(MCMSG_JOIN_TEAM);
			player = -1;
			team = -99;
			slot = -99;
		}

		DPID player;
		char team;
		char slot;
};
*/

//---------------------------------------------------------------------------

/*
class MCMSG_RemoveForce:public FIGuaranteedMessageHeader
{
	public:	
		void Init()
		{
			FIGuaranteedMessageHeader::Init();
			SetType(MCMSG_REMOVE_FORCE);
			slotNumber = 0;
			lanceNumber = 0;
		}

		unsigned char slotNumber;
		unsigned char lanceNumber;
};
*/

//---------------------------------------------------------------------------

class MCMSG_Generic {

	public:

		unsigned char		type;

	public:

		MCMSG_Generic (void) {
			init();
		}

		void init (void) {
			type = MCMSG_GENERIC;
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerCID {

	public:

		unsigned char		type;
		char				commanderID;
		unsigned char		subType;
		unsigned char		rejoin;			// F14: accepted back into a running mission
		unsigned int		rejoinToken;	// F14: what to show the host to come back (0 = none)
		
	public:

		MCMSG_PlayerCID (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_CID;
			commanderID = -1;
			subType = 0;
			rejoin = 0;
			rejoinToken = 0;
		}

};

//---------------------------------------------------------------------------

class MCMSG_PlayerUpdate {

	public:

		unsigned char		type;
		char				stage;
		float				senderTime;
		char				sessionIPAddress[16];
		char				versionStamp[15];
		unsigned int		dataHash;		// join request: hash of the game data files
		MC2Player			info;
		unsigned int		rejoinToken;	// join request (F14): the token of the slot to come back to
		char				rejoinCID;		// join request (F14): that slot (-1: a new player)

	public:

		MCMSG_PlayerUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_UPDATE;
			senderTime = -1.0;
			stage = 0;
			rejoinToken = 0;
			rejoinCID = -1;
		}
};

//---------------------------------------------------------------------------

class MCMSG_MissionSettingsUpdate {

	public:

		unsigned char		type;
		MissionSettings		missionSettings;

	public:

		MCMSG_MissionSettingsUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_MISSION_SETTINGS_UPDATE;
		}
};

//---------------------------------------------------------------------------

class MCMSG_MissionSetup {

	public:

		unsigned char		type;
		int				randomSeed;
		char				subType;
		char				commandersToLoad[MAX_MC_PLAYERS][3];
		CompressedMech		mechData;

	public:

		MCMSG_MissionSetup (void) {
			init();
		}

		void init (void) {
			type = MCMSG_MISSION_SETUP;
			subType = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerInfo {

	public:

		unsigned char		type;
		char				commanderID;

	public:

		MCMSG_PlayerInfo (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_INFO;
			commanderID = -1;
		}
};

//---------------------------------------------------------------------------

class MCMSG_Chat {

	//GUARANTEED

	public:
	
		unsigned char		type;
		bool				allPlayers;
		bool				isDeadChat;
		bool				hideName;
		char				commanderID;	// sender
		signed char			team;			// -1: everyone, else team only
		signed char			whisperTo;		// -1: public/team, else recipient commander
		char				string[];
	
	public:

		MCMSG_Chat (void) {
			init();
		}

		void init (void) {
			type = MCMSG_CHAT;
			allPlayers = false;
			isDeadChat = false;
			hideName = false;
			commanderID = -1;
			team = -1;
			whisperTo = -1;
			string[0] = '\0';
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerCheckIn {

	//GUARANTEED

	public:
	
		unsigned char		type;
		char				commanderID;

	public:

		MCMSG_PlayerCheckIn (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_CHECK_IN;
			commanderID = -1;
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerSetup {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		moverData[MAX_MULTIPLAYER_MOVERS];

	public:

		MCMSG_PlayerSetup (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_SETUP;
			for (int i = 0; i < MAX_MULTIPLAYER_MOVERS; i++)
				moverData[i] = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerInsignia {

	public:

		unsigned char		type;
		char				commanderID;
		char				fileName[64];
		int				dataSize;
		unsigned char		data[];

	public:

		MCMSG_PlayerInsignia (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_INSIGNIA;
		}
};

//---------------------------------------------------------------------------

class MCMSG_StartMission {

	//GUARANTEED

	public:

		unsigned char	type;
		int			huh;
	

	public:

		MCMSG_StartMission (void) {
			init();
		}

		void init (void) {
			type = MCMSG_START_MISSION;
			huh = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_EndMission {

	//GUARANTEED

	public:

		unsigned char	type;
		int             teamScore[MAX_MC_PLAYERS];
		int             playerScore[MAX_MC_PLAYERS];
		int             result;
		// final match stats: a hit just before the end may not have reached
		// the clients in a mover update yet
		short           kills[MAX_MC_PLAYERS];
		short           mechKills[MAX_MC_PLAYERS];
		short           losses[MAX_MC_PLAYERS];
		int             damageDealt[MAX_MC_PLAYERS];
		int             damageTaken[MAX_MC_PLAYERS];

	public:

		MCMSG_EndMission (void) {
			init();
		}

		void init (void) {
			type = MCMSG_END_MISSION;
			result = -1;
		}
};

//---------------------------------------------------------------------------

class MCMSG_LeaveSession {

	public:

		unsigned char	type;
		unsigned char	subType;
		char			commanderID;

	public:

		MCMSG_LeaveSession (void) {
			init();
		}

		void init (void) {
			type = MCMSG_LEAVE_SESSION;
			subType = 0;
			commanderID = -1;
		}
};

//---------------------------------------------------------------------------

class MCMSG_PlayerOrder {

	//GUARANTEED

	public:

		unsigned char	type;
		char			commanderID;
		unsigned char	flags;			// 1 = queued (waypoint), 2 = lay mines
		unsigned char	moverIndex;		// net roster index of the ordered mover
		unsigned short	group;			// orders with the same group: one group order
		float			location[2];
		unsigned int	tacOrderChunk[2];

	public:

		MCMSG_PlayerOrder (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_ORDER;
			commanderID = -1;
			flags = 0;
			moverIndex = 0;
			group = 0;
			location[0] = 0.0;
			location[1] = 0.0;
			tacOrderChunk[0] = 0;
			tacOrderChunk[1] = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_HoldPosition {

	public:

		unsigned char	type;
		char			commanderID;
		unsigned short	flags;
		unsigned char	numMovers;
		unsigned char	fireFromCurrentPos;
		unsigned char	moverIndex[MAX_LOCAL_MOVERS];
		char			attackRange[MAX_LOCAL_MOVERS];

	public:

		MCMSG_HoldPosition (void) {
			init();
		}

		void init (void) {
			type = MCMSG_HOLD_POSITION;
			commanderID = -1;
			flags = 0;
			numMovers = 0;
			fireFromCurrentPos = 0;
		}
};

//---------------------------------------------------------------------------

#define MOVERGROUP_ACTION_DEFAULT			0
#define	MOVERGROUP_ACTION_HOLDPOSITION_OFF	1
#define	MOVERGROUP_ACTION_HOLDPOSITION_ON	2

class MCMSG_PlayerMoverGroup {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		action;
		char				commanderID;
		char				groupId;
		unsigned short		moverGroupInfo;

	public:

		MCMSG_PlayerMoverGroup (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_MOVERGROUP;
			commanderID = -1;
			groupId = -1;
			moverGroupInfo = 0;
		}

};

//---------------------------------------------------------------------------

class MCMSG_PlayerArtillery {

	//GUARANTEED

	public:

		unsigned char		type;
		float				location[2];
		unsigned int		chunk;

		MCMSG_PlayerArtillery (void) {
			init();
		}

		void init (void) {
			type = MCMSG_PLAYER_ARTILLERY;
			location[0] = 0.0;
			location[1] = 0.0;
			chunk = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_MoverUpdate {

	public:

		unsigned char		type;
		int                 teamScore[MAX_MC_PLAYERS];
		int                 playerScore[MAX_MC_PLAYERS];
		unsigned short		updateId;
		unsigned char		numRLEs;
		unsigned char		moveData[];

	public:

		MCMSG_MoverUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_MOVER_UPDATE;
			updateId = 0xFFFF;
			numRLEs = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_TurretUpdate {

	public:

		unsigned char		type;
		unsigned short		updateId;
		char				targetList[];

	public:

		MCMSG_TurretUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_TURRET_UPDATE;
			updateId = 0xFFFF;
			for (int i = 0; i < MAX_MULTIPLAYER_TURRETS; i++)
				targetList[i] = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_MoverWeaponFireUpdate {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		numRLEs;
		unsigned char		weaponFireData[];

	public:

		MCMSG_MoverWeaponFireUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_MOVER_WEAPONFIRE_UPDATE;
			numRLEs = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_TurretWeaponFireUpdate {

	//GUARANTEED

	public:

		unsigned char		type;
		char				numTurrets;
		unsigned short		info[];

	public:

		MCMSG_TurretWeaponFireUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_TURRET_WEAPONFIRE_UPDATE;
			numTurrets = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_MoverCriticalUpdate {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		numCritHitChunks[MAX_MULTIPLAYER_MOVERS];
		unsigned char		numRadioChunks[MAX_MULTIPLAYER_MOVERS];
		unsigned char		chunk[];

	public:

		MCMSG_MoverCriticalUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_MOVER_CRITICAL_UPDATE;
			for (int i = 0; i < MAX_MULTIPLAYER_MOVERS; i++) {
				numCritHitChunks[i] = 0;
				numRadioChunks[i] = 0;
			}
		}
};

//---------------------------------------------------------------------------

class MCMSG_WeaponHitUpdate {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		numWeaponHits;
		unsigned int		weaponHitChunk[];

	public:

		MCMSG_WeaponHitUpdate (void) {
			init();
		}

		void init() {
			type = MCMSG_WEAPONHIT_UPDATE;
			numWeaponHits = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_WorldUpdate {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned char		numWorldChanges;
		unsigned char		numArtilleryStrikes;
		unsigned int		worldChunk[];

	public:

		MCMSG_WorldUpdate (void) {
			init();
		}

		void init (void) {
			type = MCMSG_WORLD_UPDATE;
			numWorldChanges = 0;
			numArtilleryStrikes = 0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_Reinforcement {

	public:

		unsigned char	type;
		unsigned char	stage;
		unsigned char	rosterIndex;
		int			vehicleID;
		char			pilotName[24];
		char			commanderID;
		float			location[2];

	public:

		MCMSG_Reinforcement (void) {
			init();
		}

		void init (void) {
			type = MCMSG_REINFORCEMENT;
			stage = 0;
			rosterIndex = 255;
			vehicleID = 0;
			pilotName[0] = '\0';
			commanderID = 0;
			location[0] = 0.0;
			location[1] = 0.0;
		}
};

//---------------------------------------------------------------------------

class MCMSG_NewServer {

	public:

		unsigned char	type;
		char			ipAddress[16];

	public:

		MCMSG_NewServer (void) {
			init();
		}

		void init (void) {
			type = MCMSG_NEW_SERVER;
			ipAddress[0] = '\0';
		}

};

//---------------------------------------------------------------------------

class MCMSG_FileReport {

	//GUARANTEED

	public:

		unsigned char		type;
		unsigned int		checkSum;
		GUID				fileGuid;
		char				fileName[];

		MCMSG_FileReport (void) {
			init();
		}

		void init() {
			type = MCMSG_FILE_REPORT;
			checkSum = 0;
			fileName[0] = '\0';
			memset(&fileGuid,0,sizeof(GUID));
		}
};

//---------------------------------------------------------------------------

/*
class MCMSG_PassValue {

	public:

		int			value[2];

	public:

		MCMSG_PassValue (void) {
			init();
		}

		void init (void) {
			value[0] = -1;
			value[1] = -1;
		}
};
*/

#pragma warning (default : 4200)

#pragma pack()

//***************************************************************************

typedef enum {
	VERSION_STATUS_UNKNOWN,
	VERSION_STATUS_GOOD,
	VERSION_STATUS_BAD,
	NUM_VERSION_STATUS_TYPES
} VersionStatus;

class GosNetSession;
class GosNetScanner;

// One world change (mine, fire, artillery, capture, ...) sent by the host.
#pragma pack(1)
typedef struct _NetWorldEvent {
	unsigned char	type;			// WORLDCHUNK_*
	unsigned char	pad;
	short			a;				// tile row / commander / code ...
	short			b;
	int				c;				// part id / param ...
	int				d;
	float			x;
	float			y;
} NetWorldEvent;
#pragma pack()

#define	MAX_NET_WORLD_EVENTS		512
class MultiPlayer {

	public:

		// Counts MultiPlayer objects (one per host or join; only one exists at
		// a time): screens that keep per-room state compare it to notice they
		// are in a new room. Static because init() clears the object.
		static inline unsigned long	instanceSerial = 0;

		// LAN transport state (see multplyr.cpp)
		GosNetSession*		net;
		GosNetScanner*		scanner;
		char				scanAddress[64];
		bool				scanBroadcast;
		double				scanQueryTime;
		double				sessionSeenTime[MAX_SESSIONS];
		long				joinResult;			// 0 pending, 1 accepted, <0 MPLAYER_ERR_*
		unsigned int		dataHash;
		MC2Player			lastSentPlayerInfo[MAX_MC_PLAYERS];
		MissionSettings		lastSentMissionSettings;
		double				lastSyncTime;
		bool				missionSetupReceived;
		bool				pumping;
		long				lastMessageSize;
		NetWorldEvent		worldEvents[MAX_NET_WORLD_EVENTS];
		long				numWorldEvents;
		unsigned int		lastMoveChunkSent[MAX_MULTIPLAYER_MOVERS];
		unsigned int		lastStatusChunkSent[MAX_MULTIPLAYER_MOVERS];
		unsigned short		lastSpeedCapSent[MAX_MULTIPLAYER_MOVERS];
		long				lastTurretTargetSent[MAX_MULTIPLAYER_TURRETS];
		double				lastFullUpdateTime;
		double				nextMissionStatusCheck;
		long				missionTeams;		// new modes: most teams seen playing (host)
		bool				onLAN;
		bool				hostLeft;
		char				lostHostName[64];	// set when the host's connection dropped
		VersionStatus		versionStatus;
		long				numSessions;
		bool				availableCIDs[MAX_MC_PLAYERS];
		MC2Session			sessionList[MAX_SESSIONS];
		unsigned long		teamSeniority[MAX_TEAMS];
		static long			colors[MAX_COLORS];
		char				colorsCID[MAX_COLORS];
		char				sessionIPAddress[16];
		bool				sessionScanning;
		bool				sessionScanningError;
		bool				sessionScanningPersistent;
		bool				fitStart;
		long				numFitPlayers;
		MissionSettings		missionSettings;
		char				commandersToLoad[MAX_MC_PLAYERS][3];
		CompressedMech		mechData[MAX_MC_PLAYERS][12];
		bool				locked;
		bool				inProgress;
		bool				cancelled;
		long				randomSeed;
		bool				startLogistics;
		bool				startLoading;
		bool				readyToLoad[MAX_MC_PLAYERS];
		bool				mechDataReceived[MAX_MC_PLAYERS];
		bool				missionDataLoaded[MAX_MC_PLAYERS];
		bool				missionFullySetup[MAX_MC_PLAYERS];
		bool				leaveSessionConfirmed[MAX_MC_PLAYERS];

		long				numAirStrikesUsed[MAX_MC_PLAYERS];
		long				numMinelayersUsed[MAX_MC_PLAYERS];
		long				numScoutCoptersUsed[MAX_MC_PLAYERS];
		long				numArtilleryPiecesUsed[MAX_MC_PLAYERS];
		long				numSensorProbesUsed[MAX_MC_PLAYERS];
		long				numRepairVehiclesUsed[MAX_MC_PLAYERS];
		long				numSalvageCraftUsed[MAX_MC_PLAYERS];

		long				numTeams;
		int                 teamScore[MAX_TEAMS];
		long				winningTeam;
		BuildingPtr			mainHqBuildings[MAX_TEAMS];
		long				numHqBuildings;
		long*				hqCIDs;
		BuildingPtr*		hqBuildings;
		long				numResourceBuildings;
		BuildingPtr*		resourceBuildings;
		unsigned long		numRandomResourceBuildings;

		long				mode;
		long				sessionEntry;
		unsigned char*		msgBuffer;
		long				numLocalMovers;
		long				numMovers;
		long				numTurrets;
		unsigned char		moverRosterRLE[MAX_MULTIPLAYER_MOVERS];
		long				numMoverRosterRLE;
		MoverPtr			localMovers[MAX_LOCAL_MOVERS];
		MoverPtr			moverRoster[MAX_MULTIPLAYER_MOVERS];
		MoverPtr			playerMoverRoster[MAX_MC_PLAYERS][MAX_LOCAL_MOVERS];
		TurretPtr			turretRoster[MAX_MULTIPLAYER_TURRETS];

		bool				iAmHost;
		NETPLAYER			myPlayer;
		NETPLAYER			serverPlayer;

		bool				inSession;
		bool				hostDroppedOut;
		long				commanderID;			// same as commanderId
		char				sessionName[80];
		char				playerName[80];

		//MC2Player			playerList[MAX_MC_PLAYERS];		// list of players--order doesn't matter
		MC2PlayerSlot			playerList[MAX_MC_PLAYERS];
		bool				insigniaList[MAX_MC_PLAYERS];		// list of insignia data
		long				insigniaSizeList[MAX_MC_PLAYERS];
		MC2Player			playerInfo[MAX_MC_PLAYERS];		// list of players--indexed by commanderID

		bool				playerReady[MAX_MC_PLAYERS];
		bool				inSessionScreen[MAX_MC_PLAYERS];
		bool				startPlanning;
		bool				setupMission;
		bool				startMission;
		bool				endMission;
		bool				waitingToStartMission;
		bool				preparingMission;
		float				startTime;
		bool				allUnitsDestroyed[MAX_MC_PLAYERS];
		long				missionStatus;

		//TeamInfo			teamInfo[MAX_MC_PLAYERS];

		// ChatMessageCallback is called when a chat message arrives.
		//LPMESSAGECALLBACK ChatMessageCallback;


		// Server Data
		float				pingUpdateTime;
		float				pingUpdateFrequency;
		float				moverUpdateTime;
		float				moverUpdateFrequency;
		unsigned short		moverUpdateId;
		float				turretUpdateTime;
		float				turretUpdateFrequency;
		unsigned short		turretUpdateId;
		float				worldUpdateTime;
		float				worldUpdateFrequency;
		float				lastServerUpdateTime;
		long				numWeaponHitChunks;
		unsigned long		weaponHitChunks[MAX_WEAPONHIT_CHUNKS];
		long				numWorldChunks;
		unsigned long		worldChunks[MAX_WORLD_CHUNKS];
		unsigned long		serverOrder[MAX_MC_PLAYERS];
		long				reinforcements[MAX_MC_PLAYERS][2];	// index 0 = current reinforcement, index 1 = current recoverery
		char				reinforcementPilot[MAX_MC_PLAYERS][32];
		
		bool				isMPlayerGame;
		long				badSessionCounter;
		float				warpFactor;

		long				totalLoad;
		long				moverWeaponFireLoad;
		long				turretWeaponFireLoad;
		long				moverCriticalLoad;
		long				weaponHitLoad;
		long				worldStateLoad;
		long				maxTotalLoad;
		long				maxMoverWeaponFireLoad;
		long				maxTurretWeaponFireLoad;
		long				maxMoverCriticalLoad;
		long				maxWeaponHitLoad;
		long				maxWorldLoad;
		long				maxReceiveLoad;
		long				maxReceiveSize;
		long				worldChunkTally[NUM_WORLDCHUNK_TYPES];


		char				currentChatMessages[MAX_STORED_CHATS][MAX_CHAT_LENGTH];
		long				currentChatMessagePlayerIDs[MAX_STORED_CHATS];
		long				chatCount;

		static bool			launchedFromLobby;
		static bool			registerZone;
		static long			presetDropZones[MAX_MC_PLAYERS];

	public:

		void* operator new (size_t mySize);

		void operator delete (void* us);
		
		void init (void);

		long setup (void);

		// initUpdateFrequencies initializes the update frequencies from the 
		// prefs.cfg file if the entries exist.  Otherwise, it uses defaults.
		void initUpdateFrequencies (void);

		// initStartupParameters is called by both init() and 
		// leaveSession()
		void initStartupParameters (bool fresh);

		void resetForNewGame (void);


		MultiPlayer (void) {
			init();
			++instanceSerial;
		}
		
		void destroy (void);

		~MultiPlayer (void) {
			destroy();
		}

		bool isServer (void) {
				return(iAmHost && inSession);
		}

		void setServer (NETPLAYER player, char playerIPAddress[16]);

		bool isHost (void) {
			return(isServer());
		}

		void setMode (long newMode);

		VersionStatus getVersionStatus (void) {
			return(versionStatus);
		}

		long update (void);
		void updateAfterLogic (void);

		// Round trip to a player in ms (hold-Tab stats, F12): the host measures
		// it, clients show what the host last sent. 0 for the host itself.
		long playerPingMs (long commanderId);
		unsigned short		hostPingMs[MAX_MC_PLAYERS];

		// F14: a player who lost the connection comes back to the running
		// mission (multplyr_rejoin.cpp, mprejoin.h)
		enum { REJOIN_NONE = 0, REJOIN_LOADING, REJOIN_SENDING };
		unsigned int		rejoinTokens[MAX_MC_PLAYERS];	// host: each player's token
		unsigned char		rejoinStage[MAX_MC_PLAYERS];	// host: REJOIN_*
		long				rejoinCursor[MAX_MC_PLAYERS];	// host: where the snapshot is
		short				rosterSpawn[MAX_MULTIPLAYER_MOVERS];	// reinforcement vehicle per slot (-1: mission load)
		short				nextSpawnVehicle;				// set around BringInReinforcement
		short				forcedRosterIndex;				// client: the slot the host named (-1: first free)
		unsigned int		myRejoinToken;					// client: the host's token for us
		unsigned int		wantRejoinToken;				// client: join to come back to this slot
		char				wantRejoinCID;
		bool				rejoining;						// client: this join came back into a mission
		bool				rejoinLoading;					// client: the mission is not loaded yet
		bool				rejoinSynced;					// client: the host's snapshot arrived
		bool				kickedByHost;					// client: the host removed us (F15); outlives closeSession

		long beginSessionScan (char* ipAddress, bool persistent = true);

		long endSessionScan (void);

		bool getSessionScanFailed (void) {
			return(sessionScanningError);
		}

		MC2Session* getSessions (long& sessionCount);

		// for read purposes
		const MC2Player* getPlayers (long& playerCount);

		// for write purposes....
		MC2Player* getPlayerInfo( long commanderID )
		{
			if (commanderID < 0 || commanderID >= MAX_MC_PLAYERS)
				return NULL;
			return &playerInfo[commanderID];
		}

		bool hostSession(char* sessionName, char* playerName, long mxPlayers);

		long joinSession (MC2Session* session, char* playerName);
		// The same in steps, for screens that keep drawing while it runs
		// (F14): beginJoin, then pollJoin every frame until it is not 0
		// (1 joined, <0 MPLAYER_ERR_*).
		long beginJoin (MC2Session* session, char* playerName);
		long pollJoin (void);
		MC2Session			joinTarget;
		double				joinDeadline;

		bool getOnLAN (void) {
			return(onLAN);
		}

		bool isServerMissing (void);

		void updateSessionData (MC2SessionData* sessionData);

		void setLocked (bool set);

		void setCancelled (bool set);

		void setInProgress (bool set);

		bool getLocked (void) {
			return(locked);
		}

		bool getLaunchedFromLobby (void) {
			return(launchedFromLobby);
		}

		bool getInProgress (void) {
			return(inProgress);
		}

		void addTeamScore (int teamID, int score);

		long closeSession (void);

		void logMessage (NETMESSAGE* message, bool sent);
		
		long bootPlayer (NETPLAYER bootedPlayer);

		void sendMessage (NETPLAYER player,
						  void* data,
						  int dataSize,
						  bool guaranteed,
						  bool toSelf = true);

		bool hostGame (char* sessionName, char* playerName, long nPlayers);

		long joinGame (char* ipAddress, char* sessionName, char* playerName);

		bool waitTillStartLoading (void);

		bool waitTillMechDataReceived (void);

		bool waitTillMissionLoaded (void);

		bool waitTillMissionSetup (void);

		bool waitForSessionEntry (void);

		bool playersReadyToLoad (void);

		void handlePlayerLeftSession (NETPLAYER leftPlayer);

		void handleTerminateSession (void);

		bool launchBrowser (const char* link);

		void initParametersScreen (void);

		void setDefaultPlayerInfo (void);

		void initSpecialBuildings (char commandersToLoad[8][3]);

		char* getPlayerName (void) {
			return(playerName);
		}

		void addToLocalMovers (MoverPtr mover);

		void removeFromLocalMovers (MoverPtr mover);

		void addToMoverRoster (MoverPtr mover);

		bool canAddToMoverRoster (void)
		{
			for (long i = 0; i < MAX_MULTIPLAYER_MOVERS; i++)
				if (!moverRoster[i])
					return true;
			return false;
		}

		void removeFromMoverRoster (MoverPtr mover);

		void addToTurretRoster (TurretPtr turret);

		void addToPlayerMoverRoster (long playerCommanderID, MoverPtr mover);

		void removeFromPlayerMoverRoster (MoverPtr mover);

		long getNumWorldChunks (void) {
			return(numWorldChunks);
		}

		void clearWorldChunks (void) {
			numWorldChunks = 0;
		}

		long setClosestColor (long colorIndex, long commanderID);

		long setNextFreeColor (long commanderID);

		void setColor (long colorIndex, long commanderID);

		void setPlayerBaseColor (long commanderID, long colorIndex);

		void setPlayerTeam (long commanderID, long teamID);

		void calcPlayerRanks (void);

		long addWorldChunk (WorldChunkPtr chunk);

		long addMissionScriptMessageChunk (long code, long param1);

//		long addTerrainAlignmentChunk (GameObjectPtr object, long alignment);

		long addArtilleryChunk (long artilleryType, long teamId, Stuff::Vector3D location, long seconds);

		long addMineChunk (long tileR, long tileC, long teamId, long mineState, long explosionType);

		long addLightOnFireChunk (GameObjectPtr object, long seconds);

		long addPilotKillStat (MoverPtr mover, long vehicleClass);

		long addScoreChunk (long commanderID, long score);

		// where: the victim's position (a roguelike enemy may drop a supply crate)
		long addKillLossChunk (long killerCID, long loserCID, bool mech = false, const Stuff::Vector3D* where = nullptr);

		long addCaptureBuildingChunk (BuildingPtr building, long prevCommanderID, long newCommanderID);

		long addEndMissionChunk (void);

		long grabWorldChunks (unsigned long* packedChunkBuffer);

		long updateWorldChunks (void);

		long getNumWeaponHitChunks (void) {
			return(numWeaponHitChunks);
		}

		void clearWeaponHitChunks (void) {
			numWeaponHitChunks = 0;
		}

		long addWeaponHitChunk (WeaponHitChunkPtr chunk);

		long addWeaponHitChunk (GameObjectPtr target, WeaponShotInfoPtr shotInfo, bool isRefit = false);

		void grabWeaponHitChunks (unsigned long* packedChunkBuffer, long numChunks);

		long updateWeaponHitChunks (void);

		long getHomeTeamPlayers (DWORD* playerIdList);

		long getEnemyTeamPlayers (DWORD* playerIdList);

		bool processGameMessage (NETMESSAGE* msg);

		void processMessages (void);

		long findPlayer (NETPLAYER player) {
			if (!player)
				return(-1);
			// a slot kept after its player left may share a reused number
			// with a connected one: the connected one first (F14)
			long left = -1;
			for (long i = 0; i < MAX_MC_PLAYERS; i++)
				if (playerInfo[i].player == player && playerInfo[i].commanderID > -1) {
					if (!playerInfo[i].leftSession)
						return(i);
					if (left < 0)
						left = i;
				}
			return(left);
		}

		// LAN transport helpers (multplyr.cpp)
		void pumpNetwork (unsigned int waitMs = 0);
		void processNetMessage (NETPLAYER sender, const unsigned char* data, int size);
		void handlePeerConnected (int peer);
		void handlePeerDisconnected (int peer);
		void hostHandleJoinRequest (NETPLAYER sender, MCMSG_PlayerUpdate* msg);
		void syncLobbyState (void);
		void refreshDiscoveryInfo (void);
		void updateSessionScan (void);
		long numActivePlayers (void);

		void applyNewModeRules (void);
		// new LAN modes (multplyr_coop.cpp)
		// The logistics data holds a preparation for the room's current map,
		// budget and faction (set by the room, MPParameterScreen). When false
		// the local drop is reported empty with the whole budget left.
		bool localPreparationCurrent = false;
		void sendLoadoutIfChanged (void);
		void handleLoadout (NETPLAYER sender, const unsigned char* data, int size);
		void clearLoadouts (long commanderID = -1);	// -1: everybody's
		void sendAmmoUpdate (void);
		void handleAmmoUpdate (NETPLAYER sender, const unsigned char* data, int size);
		void sendCoopResult (bool success);
		void handleCoopResult (NETPLAYER sender, const unsigned char* data, int size);
		void sendObjectives (void);
		void handleObjectives (NETPLAYER sender, const unsigned char* data, int size);
		void sendFog (void);
		void handleFog (NETPLAYER sender, const unsigned char* data, int size);
		void sendVersus (void);
		void handleVersus (NETPLAYER sender, const unsigned char* data, int size);
		void sendResupply (void);
		void handleResupply (NETPLAYER sender, const unsigned char* data, int size);
		void sendResupplyCall (float x, float y);
		void handleResupplyCall (NETPLAYER sender, const unsigned char* data, int size);
		void sendRunState (bool force);
		void reportRunLevel (bool success, int optionalDone);
		void runPlayerName (long commanderID, char* out, int size);
		void handleRunState (NETPLAYER sender, const unsigned char* data, int size);
		bool requestRunMod (int action, int slot, int mod);	// R5: the local player
		void runModBot (void);
		void handleRunMod (NETPLAYER sender, const unsigned char* data, int size);
		const struct _NetLoadout* getLoadout (long commanderID);	// null when unknown
		bool waitFor (bool (MultiPlayer::*done)(void), float timeoutSeconds);
		bool startLoadingReady (void);
		bool allMechDataReceived (void);
		bool allMissionDataLoaded (void);
		bool allMissionFullySetup (void);
		void addLocalChat (long commanderID, const char* text, bool hideName, bool teamOnly);
		bool sendWhisper(long recipient, const char* text);
		void recalcTeamColors (void);
		void logState (void);
		void logTraffic (void);
		void clearRosters (void);

		// F14 (multplyr_rejoin.cpp)
		void hostAcceptRejoin (NETPLAYER sender, long cid);
		void hostRejoinLoaded (long cid);
		void updateRejoins (void);
		void handleRejoin (NETPLAYER sender, const unsigned char* data, int size);
		bool rejoinDropsMessage (unsigned char type) const;
		void rememberRejoinTicket (void);

		bool calcMissionStatus (void);

		// Host: end the mission for everyone with no winner (stats, then the room)
		void abortMission (void);

		void handleChat (NETPLAYER sender, MCMSG_Chat* msg);

		void handlePlayerCID (NETPLAYER sender, MCMSG_PlayerCID* msg);

		void handlePlayerUpdate (NETPLAYER sender, MCMSG_PlayerUpdate* msg);

		void handleMissionSettingsUpdate (NETPLAYER sender, MCMSG_MissionSettingsUpdate* msg);

		void handlePlayerInfo (NETPLAYER sender, MCMSG_PlayerInfo* msg);

		void handlePlayerCheckIn (NETPLAYER sender, MCMSG_PlayerCheckIn* msg);

		void handlePlayerSetup (NETPLAYER sender, MCMSG_PlayerSetup* msg);

		void handlePlayerInsignia (NETPLAYER sender, MCMSG_PlayerInsignia* msg);

		void handleMissionSetup (NETPLAYER sender, MCMSG_MissionSetup* msg);

		void handleStartPlanning (NETPLAYER sender);

		void handleReadyForBattle (NETPLAYER sender, MCMSG_PlayerCheckIn* msg);

		void handleStartMission (NETPLAYER sender);
		
		void handleEndMission (NETPLAYER sender, MCMSG_EndMission* msg);
		
		void handleReinforcement (NETPLAYER sender, MCMSG_Reinforcement* msg);

		void handleNewServer (NETPLAYER sender, MCMSG_NewServer* msg);

		void handleLeaveSession (NETPLAYER sender, MCMSG_LeaveSession* msg);

		void handleHoldPosition (NETPLAYER sender, MCMSG_HoldPosition* msg);

		void handlePlayerOrder (NETPLAYER sender, MCMSG_PlayerOrder* msg);

		void handlePlayerMoverGroup (NETPLAYER sender, MCMSG_PlayerMoverGroup* msg);
		
		void handlePlayerArtillery (NETPLAYER sender, MCMSG_PlayerArtillery* msg);

		void handleMoverUpdate (NETPLAYER sender, MCMSG_MoverUpdate* msg);

		void handleTurretUpdate (NETPLAYER sender, MCMSG_TurretUpdate* msg);

		void handleMoverWeaponFireUpdate (NETPLAYER sender, MCMSG_MoverWeaponFireUpdate* msg);

		void handleTurretWeaponFireUpdate (NETPLAYER sender, MCMSG_TurretWeaponFireUpdate* msg);

		void handleMoverCriticalUpdate (NETPLAYER sender, MCMSG_MoverCriticalUpdate* msg);

		void handleWeaponHitUpdate (NETPLAYER sender, MCMSG_WeaponHitUpdate* msg);

		void handleWorldUpdate (NETPLAYER sender, MCMSG_WorldUpdate* msg);

		void sendChat (NETPLAYER receiver, char team, char* chatString);
		void sendPlayerActionChat(NETPLAYER receiver, const char* playerName, unsigned long resID );

		void sendPlayerCID (NETPLAYER receiver, unsigned char subType, char CID);

		void sendPlayerUpdate (NETPLAYER receiver, long stage, long commanderID);

		void sendMissionSettingsUpdate (NETPLAYER receiver);

		void sendPlayerInfo (NETPLAYER receiver);

		void sendPlayerCheckIn (void);

		void sendPlayerSetup (void);

		void sendPlayerInsignia (char* insigniaFileName, unsigned char* insigniaData, long insigniaDataSize);

		void sendMissionSetup (NETPLAYER receiver, long stage, CompressedMech* mechData);

		void sendStartPlanning (void);

		void sendStartMission (void);

		void sendEndMission (long result);

		void sendReinforcement (long vehicleID, long rosterIndex, const char pilotName[16], long commanderID, Stuff::Vector3D pos, unsigned char stage);

		void sendNewServer (void);

		void sendLeaveSession (char subType, char commanderID);

		void sendPlayerOrder (TacticalOrderPtr tacOrder,
							  bool needsSelection,
							  long numMovers,
							  MoverPtr* moverList,
							  long numGroups = 0,
							  MoverGroupPtr* groupList = NULL,
  							  bool queuedOrder = false);

		void sendHoldPosition (void);

		void sendPlayerMoverGroup (long groupId,
								   long numMovers,
								   MoverPtr* moverList,
								   long point);

		void sendPlayerArtillery (long strikeType, Stuff::Vector3D location, long seconds);
			
		long sendPing(void);

		void sendMoverUpdate (void);

		void sendTurretUpdate (void);

		void sendMoverWeaponFireUpdate (void);

		void sendTurretWeaponFireUpdate (void);

		void sendMoverCriticalUpdate (void);

		void sendWeaponHitUpdate (void);

		void sendWorldUpdate (void);

		void sendFile (char* path, char* fileName);

		void sendReadyForBattle (void);

		void sendPrepareMission (void);

		void sendFileInquiry (char* filename);

		long updateServer (void);

		void buildMoverRosterRLE (void);

		long updateClients (bool forceIt = false);

		bool isMyTeammate (DWORD playerId);

		bool allPlayersCheckedIn (void);

		bool allPlayersReady (void);
		// every player's mods change the game like the host's (their game part, F9)
		bool gameModsMatch (void);

		void switchServers (void);

		void calcDropZones (char dropZonesCID[8], char hqs[MAX_TEAMS], const char* missionName = NULL);

		long saveTranscript (const char* fileName, bool debugging = false);

		void playerLeftGame (DWORD playerId);

		// call this to exit the current session.
		void leaveSession (void);

		void getChatMessages( char** buffer, long* playerIDs, long& count );

		void redistributeRP();
};

bool StartupNetworking (void);
void ResetNetworking (void);
void ShutdownNetworking (void);

extern MultiPlayer* MPlayer;

//***************************************************************************

// Host-authoritative damage to buildings, terrain objects, turrets and gates:
// a network client applies only the hits the host sends (MCMSG_WEAPONHITUPDATE),
// not its own local ones, or it would count each hit twice.
bool MPClientSkipsLocalHit (void);

#endif

