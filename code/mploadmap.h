#ifndef MPLOADMAP_H
#define MPLOADMAP_H
/*************************************************************************************************\
MPLoadMap.h			: Interface for the MPLoadMap component.
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

//*************************************************************************************************

#ifndef LOGISTICSDIALOG_H
#include"logisticsdialog.h"
#endif

#include"asystem.h"
#include"alistbox.h"
#include"attributemeter.h"
#include"simplecamera.h"

#ifndef AANIM_H
#include"aanim.h"
#endif

class aButton;



class MPLoadMap : public LogisticsDialog
{
public:
	
	MPLoadMap();
	virtual ~MPLoadMap();
	
	void init(FitIniFile* file);
	bool isDone();
	virtual void		begin();
	virtual void		end();
 	virtual void		render( int xOffset, int yOffset );
	virtual void		render();
	virtual void		update();
	virtual int			handleMessage( unsigned long, unsigned long );

	void				beginSingleMission();

	const char* getMapFileName(){ return selMapName; }

	static void			getMapNameFromFile( const char* pFileName, char* pBuffer, long bufferLength );

	// F13: a map's game mode is its heading in the map list: IDS_MP_LM_COOP
	// for co-op maps, otherwise IDS_MP_LM_TYPE0 + its MissionType (0 when
	// the file cannot be read or is not a multiplayer map).
	static long			mapModeKey( const char* pFileName );
	// The modes the map list offers (Multi.csv, then loose multiplayer
	// maps), each with its first map. Returns how many.
	static long			listModes( long* keys, char (*firstMaps)[64], long maxModes );
	// Only list maps of this mode (0: every map).
	void				setModeFilter( long key ) { modeFilter = key; }




private:
	int indexOfButtonWithID(int id);
	void seedDialog( bool bSeedSingle );
	void seedFromCampaign();



	aListBox				mapList;
	aLocalizedListItem	templateItem;

	EString					selMapName;

	bool					bIsSingle;
	long					modeFilter;



	void	updateMapInfo();
	void	seedFromFile( const char* pFileName );
	void	addFile( const char* pFileName, bool bSeedSingle );



};



//*************************************************************************************************
#endif  // end of file ( MPLoadMap.h )
