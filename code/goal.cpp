//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef GOAL_H
#include"goal.h"
#endif

#ifndef GAMEOBJ_H
#include"gameobj.h"
#endif

#ifndef TERROBJ_H
#include"terrobj.h"
#endif

#ifndef GATE_H
#include"gate.h"
#endif

#ifndef OBJMGR_H
#include"objmgr.h"
#endif

#ifndef BLDNG_H
#include"bldng.h"
#endif

#include"heap.h"
#include"mclib.h"

extern UserHeapPtr missionHeap;

//***************************************************************************

long adjCell[4][2] = {
	{-1, 0},
	{0, 1},
	{1, 0},
	{0, -1}
};

long recurseCount = 0;

//***************************************************************************

void* GoalObject::operator new (size_t ourSize) {

	void *result = missionHeap->Malloc(ourSize);
	return(result);
}

//---------------------------------------------------------------------------

void GoalObject::operator delete (void* us) {

	missionHeap->Free(us);
}

//---------------------------------------------------------------------------

void GoalObject::init (void) {

	used = false;
	type = GOAL_OBJECT;
	id = -1;
	name[0] = '\0';
	links = NULL;
	controller = NULL;
	info.object.WID = 0;
	next = NULL;
	prev = NULL;
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void GoalObject::destroy (void) {

}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//***************************************************************************
// ACTION GOAL MANAGER
//***************************************************************************

//#ifdef USE_REGION_MAP

void* GoalManager::operator new (size_t ourSize) {

	void *result = missionHeap->Malloc(ourSize);
	return(result);
}

//---------------------------------------------------------------------------

void GoalManager::operator delete (void* us) {

	missionHeap->Free(us);
}

//---------------------------------------------------------------------------

void GoalManager::init (void) {

	numGoalObjects = 0;
	goalObjectPoolSize = 0;
	goalObjects = NULL;
	goalObjectPool = NULL;

	numRegions = 0;

	fillStack = NULL;
	fillStackIndex = 0;
}

//---------------------------------------------------------------------------

void GoalManager::destroy (void) {

	if (goalObjectPool) {
		missionHeap->Free(goalObjectPool);
		goalObjectPool = NULL;
	}
	numGoalObjects = 0;
	goalObjectPoolSize = 0;
}

//---------------------------------------------------------------------------

void GoalManager::clear (void) {

	goalObjects = NULL;
	numGoalObjects = 0;
	for (long i = 0; i < goalObjectPoolSize; i++)
		goalObjectPool[i].used = false;

	numRegions = 0;
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void GoalManager::setup (long poolSize) {

	goalObjectPoolSize = poolSize;
	if (goalObjectPoolSize  < 10)
		Fatal(0, " GoalManager.setup: goalObjectPoolSize must be greater than 10 ");

	goalObjectPool = (GoalObjectPtr)missionHeap->Malloc(sizeof(GoalObject) * goalObjectPoolSize);
	clear();
}

//---------------------------------------------------------------------------

//------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------

void GoalManager::build (void) {
	
	//For temps, pull 'em off the windows heap.  IT can resize.  OURS cannot!!!!
	fillStack = (short*)malloc(FILL_STACK_SIZE * sizeof(short));
	gosASSERT(fillStack != NULL);
	fillStackIndex = 0;

	//--------------------------------
	// First, get the list of walls...
	GameObjectPtr wallObjects[MAX_WALL_OBJECTS];
	(void)(ObjectManager->getSpecificObjects(BUILDING, BUILDING_SUBTYPE_WALL, wallObjects, MAX_WALL_OBJECTS));


	free(fillStack);
	fillStack = NULL;
	fillStackIndex = 0;
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//***************************************************************************
