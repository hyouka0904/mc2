//---------------------------------------------------------------------------
//
// Heap.cpp -- This file contains the definition for the Base HEAP
//		 			Manager Class.  The Base HEAP manager creates,
//		 			manages and destroys block of memory using Win32
//		 			Virtual memory calls.h
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Include Files
#ifndef HEAP_H
#include"heap.h"
#endif

#ifndef FILE_H
#include"file.h"
#endif

#include"platform_windows.h"

#include<gameos.hpp>


#include"platform_str.h" 
#include <ctype.h> // toupper
#include <stdint.h>

// Return address of the function that called the heap function, for the heap
// report ("Made by"). The old code read it off the stack at esp+4, which is
// only right for 32-bit x86 (64-bit read garbage, misaligned).
#if defined(_MSC_VER)
#include <intrin.h>
#define CallerAddress() ((unsigned long)(uintptr_t)_ReturnAddress())
#else
#define CallerAddress() ((unsigned long)(uintptr_t)__builtin_return_address(0))
#endif

//---------------------------------------------------------------------------
// Static Globals
static const char CorruptMsg[] = "Heap check failed.\n";
static const char pformat[] = "%s %s\n";

GlobalHeapRec HeapList::heapRecords[MAX_HEAPS];
HeapListPtr globalHeapList = NULL;

unsigned long memCoreLeft = 0;
unsigned long memTotalLeft = 0;

unsigned long totalSize = 0;
unsigned long totalCoreLeft = 0;
unsigned long totalLeft = 0;

bool HeapList::heapInstrumented = 0;


//---------------------------------------------------------------------------
// Macro definitions

#ifdef _DEBUG
#define SAFE_HEAP
#endif

#ifdef _DEBUG
#define CHECK_HEAP
#endif


//---------------------------------------------------------------------------
// Class HeapManager Member Functions
HeapManager::~HeapManager (void)
{
	destroy();
}
		
//---------------------------------------------------------------------------
void HeapManager::destroy (void)
{
	long result = 0;
	
	//-----------------------------
	// Remove this from the UEBER HEAP 
#ifdef CHECK_HEAP
	globalHeapList->removeHeap(this);
#endif
	
	if (committedSize)
	{
		result = VirtualFree(heap,totalSize,MEM_DECOMMIT);
		if (result == FALSE)
			result = GetLastError();
	}

	if (totalSize && memReserved && heap)
	{                 
		result = VirtualFree(heap, totalSize, MEM_RELEASE);
		if (result == FALSE)
			result = GetLastError();
	}

	init();
}
		
//---------------------------------------------------------------------------
HeapManager::HeapManager (void)
{
	init();
}
		
//---------------------------------------------------------------------------
void HeapManager::init (void)
{
	heap = NULL;
	memReserved = FALSE;
	totalSize = 0;
	committedSize = 0;
	nxt = NULL;
}
		
//---------------------------------------------------------------------------
HeapManager::operator MemoryPtr (void)
{
	return getHeapPtr();
}
		
//---------------------------------------------------------------------------
MemoryPtr HeapManager::getHeapPtr (void)
{
	if (memReserved && totalSize && committedSize && heap)
		return heap;

	return NULL;
}

//---------------------------------------------------------------------------
long HeapManager::createHeap (unsigned long memSize)
{
	heap = (MemoryPtr)VirtualAlloc(NULL,memSize,MEM_RESERVE,PAGE_READWRITE);

	if (heap)
	{
		memReserved = TRUE;
		totalSize = memSize;
		return NO_ERR;
	}

	return COULDNT_CREATE;
}

//---------------------------------------------------------------------------
long HeapManager::commitHeap (unsigned long commitSize)
{
	if (commitSize == 0)
		commitSize = totalSize;
	
	if (commitSize > totalSize)
		return ALLOC_TOO_BIG;

	if (commitSize < totalSize)
		return COULDNT_COMMIT;

	unsigned long memLeft = totalSize - committedSize;
	
	if (!memLeft)
	{
		return OUT_OF_MEMORY;
	}

	if (memLeft < commitSize)
	{
		commitSize = memLeft;
	}

	MemoryPtr result = (MemoryPtr)VirtualAlloc(heap,commitSize,MEM_COMMIT,PAGE_READWRITE);

	if (result == heap)
	{
		long actualSize = commitSize;
		committedSize += actualSize;

		#ifdef CHECK_HEAP		
		//-----------------------------
		// Add this to the UEBER HEAP 
		globalHeapList->addHeap(this);
		#endif
		
		//------------------------------
		// Store off who called this.
		// If this was a UserHeap,
		// the UserHeap class will
		// do its own unwind.
		whoMadeMe = CallerAddress();

		return NO_ERR;
	}

	return COULDNT_COMMIT;
}
		


/////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------
// Class UserHeap Member Functions
UserHeap::UserHeap (void) : HeapManager()
{
	heapName = NULL;
	gosHeap = NULL;
	heapStart = NULL;
	heapEnd = NULL;
	firstNearBlock = NULL;
	heapSize = 0;
	
	#ifdef CHECK_HEAP
	mallocFatals = TRUE;
	#else
	mallocFatals = FALSE;
	#endif	
		
	heapState = NO_ERR;
}

//---------------------------------------------------------------------------
long UserHeap::init (unsigned long memSize, const char *heapId, bool useGOS)
{
	if (heapId)
	{
		heapName = (char *)::gos_Malloc(strlen(heapId)+1);
		strcpy(heapName,heapId);
	}
	else
		heapName = NULL;
	{
		gosHeap = gos_CreateMemoryHeap(heapId,memSize);
		useGOSGuardPage = true;

		heapStart = NULL;
		heapEnd = NULL;
		firstNearBlock = NULL;
		heapSize = 0;

		// keeps the name made above (freed in destroy)
		heapState = NO_ERR;

		#ifdef _DEBUG
		recordArray = NULL;
		#endif
	}
	
	return NO_ERR;
}
	
#ifdef _DEBUG
//---------------------------------------------------------------------------
void UserHeap::startHeapMallocLog (void)
{
	if (!recordArray)
	{
		recordArray = new memRecord[NUMMEMRECORDS];
		memset(recordArray, 0, sizeof(memRecord) * NUMMEMRECORDS);
		recordCount = 0;
	}
	
	logMallocs = TRUE;
}	

//---------------------------------------------------------------------------
void UserHeap::stopHeapMallocLog (void)
{
	logMallocs = FALSE;
}	

//---------------------------------------------------------------------------
void UserHeap::dumpRecordLog (void)
{
}	
#endif
	
//---------------------------------------------------------------------------
UserHeap::~UserHeap (void)
{
	destroy();
}

//---------------------------------------------------------------------------
void UserHeap::destroy (void)
{
	HeapManager::destroy();
	{
		gos_DestroyMemoryHeap(gosHeap,false);
		gosHeap = NULL;
		if (heapName)
		{
			::gos_Free(heapName);
			heapName = NULL;
		}
	}
}
		
//---------------------------------------------------------------------------
unsigned long UserHeap::totalCoreLeft (void)
{
	unsigned long result = 0;

	if (gosHeap)
		return result;

	return(result);
}

//---------------------------------------------------------------------------
unsigned long UserHeap::coreLeft (void)
{
	unsigned long result = 0;

	if (gosHeap)
		return result;

	return(result);
}			

//---------------------------------------------------------------------------
void * UserHeap::Malloc (size_t memSize)
{
	void * result = NULL;
	if (gosHeap)
	{
		gos_PushCurrentHeap( gosHeap );
		result = gos_Malloc(memSize);
		gos_PopCurrentHeap();

		return result;
	}
	return(result);
}

//---------------------------------------------------------------------------
long UserHeap::Free (void *memBlock)
{
	if (gosHeap)
	{
		gos_PushCurrentHeap( gosHeap );
		gos_Free(memBlock);
		gos_PopCurrentHeap();

		return 0;
	}

	long result = 0;

	return(result);
}

//---------------------------------------------------------------------------
void HeapList::addHeap (HeapManagerPtr newHeap)
{
	for (long i=0;i<MAX_HEAPS;i++)
	{
		if (heapRecords[i].thisHeap == NULL)
		{
			heapRecords[i].thisHeap = newHeap;
			heapRecords[i].heapSize = newHeap->tSize();
			return;
		}
	}
}

//---------------------------------------------------------------------------
void HeapList::removeHeap (HeapManagerPtr oldHeap)
{
	for (long i=0;i<MAX_HEAPS;i++)
	{
		if (heapRecords[i].thisHeap == oldHeap)
		{
			heapRecords[i].thisHeap = NULL;
			heapRecords[i].heapSize = 0;
			return;
		}
	}
}

//---------------------------------------------------------------------------
void HeapList::update (void)
{
	totalSize = totalCoreLeft = totalLeft = 0;
	for (long i=0;i<50;i++)
	{
		if (heapRecords[i].thisHeap && (heapRecords[i].thisHeap->heapType() == USER_HEAP))
		{
			heapRecords[i].heapSize = ((UserHeapPtr)heapRecords[i].thisHeap)->tSize();
			totalSize += heapRecords[i].heapSize;

			heapRecords[i].coreLeft = ((UserHeapPtr)heapRecords[i].thisHeap)->coreLeft();
			totalLeft += heapRecords[i].coreLeft;

			heapRecords[i].totalCoreLeft = ((UserHeapPtr)heapRecords[i].thisHeap)->totalCoreLeft();
			totalCoreLeft += heapRecords[i].totalCoreLeft;
		}
		else if (heapRecords[i].thisHeap)
		{
			heapRecords[i].heapSize = heapRecords[i].thisHeap->tSize();
			totalSize += heapRecords[i].heapSize;

			heapRecords[i].coreLeft = 0;
			heapRecords[i].totalCoreLeft = 0;
		}
	}
}

bool UserHeap::pointerOnHeap (void *ptr)
{
	return true;
}

//---------------------------------------------------------------------------
//
// Edit Log
//
//---------------------------------------------------------------------------

