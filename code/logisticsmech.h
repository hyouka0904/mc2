#ifndef LOGISTICSMECH_H
#define LOGISTICSMECH_H
//===========================================================================//
//LogisticsMech.h			: Interface for the LogisticsMech component.     //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

class LogisticsPilot;

#include"logisticsvariant.h"

class LogisticsMech
{
	public:

		LogisticsMech( LogisticsVariant*, int count );
		~LogisticsMech();

		inline int getInstanceID() { return ID >> 24; }
		void	setPilot( LogisticsPilot* pPilot );
		inline LogisticsPilot* getPilot( ) { return pilot; }
		inline int getForceGroup() { return forceGroup; }
		inline void setForceGroup( int bInForceGroup ) { forceGroup = bInForceGroup; }
		inline const char* getFileName(){ return pVariant->chassis->fileName; }
		float			getMaxWeight() const { return pVariant->chassis->maxWeight; }
		long			getChassisName() const { return pVariant->chassis->chassisNameID; }
		const EString&		getName() const { return pVariant->variantName; }
		long			getComponentCount() const { return pVariant->componentCount; }
		int				getCost() const { return pVariant->getCost(); }
		const char*		getMechClass() const { return pVariant->getMechClass(); }
		int				getArmor() const { return pVariant->getArmor(); }
		int				getJumpRange() const { return pVariant->getJumpRange(); }
		int				getSpeed() const { return pVariant->getSpeed(); }
		int				getDisplaySpeed() const { return pVariant->getDisplaySpeed(); }
		int				getVariantID() const { return pVariant->ID; }

		int				getComponents( long& count, long* IDArray )
		{
			return pVariant->getComponents( count, IDArray );
		}

		void			setVariant( LogisticsVariant* pVariant );

		int				getFitID() const { return pVariant->chassis->fitID; }
		long			save( FitIniFile& file, long count );

		void			setColors( unsigned long base, unsigned long high1, unsigned long high2 );
		void			getColors( unsigned long& base, unsigned long& high1, unsigned long& high2 ) const;
		int				getIconIndex() const { return pVariant->chassis->iconPictureIndex; }

		LogisticsVariant* getVariant() { return pVariant; }

	

	private:
		LogisticsVariant* pVariant;

		unsigned long	pilotID;
		int				forceGroup; // 0 if none, 1 if otherwise
		LogisticsPilot*	pilot;
		int				ID;
		long			baseColor;
		long			highlightColor1;
		long			highlightColor2;

		// DATA

		// HELPER FUNCTIONS

		// suppress these puppies
		LogisticsMech();
		LogisticsMech& operator=( const LogisticsMech& );

};


//*************************************************************************************************
#endif  // end of file ( LogisticsMech.h )
