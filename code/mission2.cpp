#define MISSION2_CPP
/*************************************************************************************************\
mission2.cpp			: The parts of mission.cpp that we need for the mech viewer
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
\*************************************************************************************************/

#include"mission.h"

bool Mission::statisticsInitialized = 0;





void Mission::initBareMinimum()
{

	long result = 0;
	(void)result;


	if ( !mcTextureManager )
	{
		mcTextureManager = new MC_TextureManager;
		mcTextureManager->start();

	}

	//Startup the vertex array pool
	mcTextureManager->startVertices(100000);
	mcTextureManager->startShapes(10000);

	initTGLForLogistics();

	//----------------------------------------------
	// Start Appearance Type Lists.
	unsigned long spriteHeapSize = 3072000;
	if ( !appearanceTypeList )
	{
		appearanceTypeList = new AppearanceTypeList;
		gosASSERT(appearanceTypeList != NULL);
		appearanceTypeList->init(spriteHeapSize);
		gosASSERT(result == NO_ERR);

	}

	if ( !weaponEffects )
	{
		weaponEffects = new WeaponEffects;
		weaponEffects->init("Effects");
	}

	if ( statisticsInitialized == 0 )
	{
		initializeStatistics();
	}
}

void Mission::initializeStatistics()
{
}


void Mission::initTGLForLogistics()
{
	//---------------------------------------------------------
	unsigned long tglHeapSize = 4 * 1024 * 1024;

	//---------------------------------------------------------
	//Reset the lightening in case they exitted with a flash on screen!!
	TG_Shape::lighteningLevel = 0;

	//---------------------------------------------------------
	// End the Tiny Geometry Layer Heap for the Mission
	if (TG_Shape::tglHeap)
	{
		//Shut down the TGL RAM pools.
		if (colorPool)
		{
			colorPool->destroy();
			delete colorPool;
			colorPool = NULL;
		}
		
		if (vertexPool)
		{
			vertexPool->destroy();
			delete vertexPool;
			vertexPool = NULL;
		}

		if (facePool)
		{
			facePool->destroy();
			delete facePool;
			facePool = NULL;
		}

		if (shadowPool)
		{
			shadowPool->destroy();
			delete shadowPool;
			shadowPool = NULL;
		}

		if (trianglePool)
		{
			trianglePool->destroy();
			delete trianglePool;
			trianglePool = NULL;
		}
		
		TG_Shape::tglHeap->destroy();

		delete TG_Shape::tglHeap;
		TG_Shape::tglHeap = NULL;
	}

	//------------------------------------------------------
	// Start the Tiny Geometry Layer Heap for Logistics
	if ( !TG_Shape::tglHeap )
	{
		TG_Shape::tglHeap = new UserHeap;
		TG_Shape::tglHeap->init(tglHeapSize,"TinyGeom");
		
		//Start up the TGL RAM pools.
		colorPool 		= new TG_VertexPool;
		colorPool->init(2000);
		
		vertexPool 		= new TG_GOSVertexPool;
		vertexPool->init(2000);
		
		facePool 		= new TG_DWORDPool;
		facePool->init(4000);
		
		shadowPool 		= new TG_ShadowPool;
		shadowPool->init(2000);
		
		trianglePool 	= new TG_TrianglePool;
		trianglePool->init(2000);
	}
}



//*************************************************************************************************
// end of file ( mission2.cpp )
