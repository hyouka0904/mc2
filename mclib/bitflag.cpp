//******************************************************************************************
//	bitflag.cpp - This file contains the bitflag class
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//----------------------------------------------------------------------------------
// Include Files
#ifndef BITFLAG_H
#include"bitflag.h"
#endif

#ifndef HEAP_H
#include"heap.h"
#endif

#ifndef FILE_H
#include"file.h"
#endif

#ifndef TGAINFO_H
#include"tgainfo.h"
#endif

#include<gameos.hpp>

extern void memclear(void *Dest,int Length);
//------------------------------------------------------------------------
// Class BitFlag
long BitFlag::init (unsigned long numRows, unsigned long numColumns, unsigned long initialValue)
{
	rows = numRows;
	columns = numColumns;
	
	divValue = BITS_PER_BYTE;
	totalFlags = numRows * numColumns;
	totalRAM = totalFlags / divValue;
	colWidth = columns / divValue;

	flagHeap = new HeapManager;
	
	if (!flagHeap)
		return(NO_RAM_FOR_FLAG_HEAP);
		
	long result = flagHeap->createHeap(totalRAM);
	if (result != NO_ERR)
		return(result);
		
	result = flagHeap->commitHeap();
	if (result != NO_ERR)
		return(result);

	resetAll(initialValue);
		
	return(NO_ERR);
}	

//------------------------------------------------------------------------
void BitFlag::resetAll (unsigned long initialValue)
{
	//------------------------------------------
	// Set memory to initial Flag Value
	if (initialValue == 0)
	{
		memclear(flagHeap->getHeapPtr(),totalRAM);
		maskValue = 1;
	}
	else
	{
		//-----------------------------------------
		// Not zero, must jump through hoops.
		maskValue = 1;
		memset(flagHeap->getHeapPtr(),0xff,totalRAM);
	}
}

//------------------------------------------------------------------------
void BitFlag::destroy (void)
{
	delete flagHeap;
	flagHeap = NULL;
	
	init();
}	
		
		

//----------------------------------------------------------------------------------

//------------------------------------------------------------------------
// Class ByteFlag
long ByteFlag::init (unsigned long numRows, unsigned long numColumns, unsigned long initialValue)
{
	rows = numRows;
	columns = numColumns;
	
	totalFlags = numRows * numColumns;
	totalRAM = totalFlags;

	flagHeap = new HeapManager;
	
	gosASSERT(flagHeap != NULL);
		
	long result = flagHeap->createHeap(totalRAM);
	gosASSERT(result == NO_ERR);
		
	result = flagHeap->commitHeap();
	gosASSERT(result == NO_ERR);

	resetAll(initialValue);

	flagPane = new PANE;
	flagWindow = new WINDOW;
	
	flagPane->x0 = 0;
	flagPane->y0 = 0;
	flagPane->x1 = numColumns;
	flagPane->y1 = numRows;
	flagPane->window = flagWindow;
	
	flagWindow->buffer = flagHeap->getHeapPtr();
	flagWindow->x_max = numColumns-1;
	flagWindow->y_max = numRows-1;
	flagWindow->stencil = NULL;
	flagWindow->shadow = NULL;
		
	return(NO_ERR);
}	

//------------------------------------------------------------------------
void ByteFlag::resetAll (unsigned long initialValue)
{
	//------------------------------------------
	// Set memory to initial Flag Value
	if (initialValue == 0)
	{
		memclear(flagHeap->getHeapPtr(),totalRAM);
	}
	else
	{
		memset(flagHeap->getHeapPtr(),0xff,totalRAM);
	}
}

//------------------------------------------------------------------------
void ByteFlag::destroy (void)
{
	delete flagHeap;
	flagHeap = NULL;

	delete flagPane;
	delete flagWindow;

	flagPane = NULL;
	flagWindow = NULL;
	
	init();
}	
		
		

//----------------------------------------------------------------------------------
