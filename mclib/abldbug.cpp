//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//
//***************************************************************************
//
//								ABLDBUG.CPP
//
//***************************************************************************

#include<stdlib.h>
#include<string.h>

#ifndef ABLGEN_H
#include"ablgen.h"
#endif

#ifndef ABLERR_H
#include"ablerr.h"
#endif

#ifndef ABLSCAN_H
#include"ablscan.h"
#endif

#ifndef ABLSYMT_H
#include"ablsymt.h"
#endif

#ifndef ABLEXEC_H
#include"ablexec.h"
#endif

#ifndef ABLDBUG_H
#include"abldbug.h"
#endif

//***************************************************************************

//----------
// EXTERNALS

extern int32_t          level;
extern int32_t          lineNumber;
extern int              execLineNumber;
	//extern long				execStatementCount;
extern TokenCodeType	codeToken;

extern char*			codeBuffer;
extern char*			codeBufferPtr;
extern char*			codeSegmentPtr;
extern char*			statementStartPtr;

extern StackItemPtr		tos;
	//extern StackItemPtr		stackFrameBasePtr;
extern SymTableNodePtr	CurRoutineIdPtr;
extern SymTableNodePtr	symTableDisplay[];

extern long				errorCount;
extern char				curChar;
extern TokenCodeType	curToken;
extern Literal			curLiteral;
extern long				bufferOffset;
extern char				sourceBuffer[MAXLEN_SOURCELINE];
	//extern long				bufferOffset;
extern char*			bufferp;
	//extern char*			tokenp;
extern char				wordString[MAXLEN_TOKENSTRING];

extern TypePtr			IntegerTypePtr;
extern TypePtr			CharTypePtr;
extern TypePtr			RealTypePtr;
extern TypePtr			BooleanTypePtr;
extern Type				DummyType;

extern ModuleEntryPtr	ModuleRegistry;
extern ABLModulePtr*	ModuleInstanceRegistry;
extern int32_t				MaxModules;
extern int32_t				NumModulesRegistered;
extern int32_t				NumModuleInstances;
extern int32_t				MaxWatchesPerModule;
extern int32_t				MaxBreakPointsPerModule;
extern const char*			TokenStrings[NUM_TOKENS];


//extern StackItem*		stack;
//extern StackItemPtr		stackFrameBasePtr;
extern StackItemPtr		StaticDataPtr;
//extern SymTableNodePtr	CurRoutineIdPtr;

//extern long				MaxLoopIterations;

//---------------------------------------------------------------------------

long				MaxBreaks = 50;
long				MaxWatches = 50;
DebuggerPtr			debugger = NULL;

char Debugger::message[512];

extern bool			takeScreenShot;


//***************************************************************************
// WATCH MANAGER class
//***************************************************************************

void* WatchManager::operator new (size_t mySize) {

	void *result = ABLStackMallocCallback(mySize);
	return(result);
}

//---------------------------------------------------------------------------

void WatchManager::operator delete (void* us) {

	ABLStackFreeCallback(us);
}

//---------------------------------------------------------------------------

long WatchManager::init (long max) {

	maxWatches = max;
	numWatches = 0;

	watches = (WatchPtr)ABLStackMallocCallback(max * sizeof(Watch));
	if (!watches)
		return(-1);

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

void WatchManager::destroy (void) {

	if (watches) {
		ABLStackFreeCallback(watches);
		watches = NULL;
	}

	maxWatches = 0;
	numWatches = 0;
}

//---------------------------------------------------------------------------

WatchPtr WatchManager::add (SymTableNodePtr idPtr) {

	//------------------------------------------
	// This routine assumes idPtr is non-NULL...
	switch (idPtr->defn.key) {
		case DFN_CONST:
		case DFN_VAR:
		case DFN_VALPARAM:
		case DFN_REFPARAM:
		//case DFN_FIELD:
			if (idPtr->info)
				return((WatchPtr)idPtr->info);
			else if (numWatches < maxWatches) {
				idPtr->info = (char*)&watches[numWatches];
				watches[numWatches].idPtr = idPtr;
				watches[numWatches].store = false;
				watches[numWatches].breakOnStore = false;
				watches[numWatches].fetch = false;
				watches[numWatches].breakOnFetch = false;
				return(&watches[numWatches++]);
			}
			break;
        default: ;
	}

	return(NULL);
}

//---------------------------------------------------------------------------

long WatchManager::remove (SymTableNodePtr idPtr) {

	if (!idPtr)
		return(1);

	if (!idPtr->info)
		return(2);

	//------------------------------------------
	// Find this id's watch in the watch list...
	long removeIndex;
	for (removeIndex = 0; removeIndex < numWatches; removeIndex++)
		if (&watches[removeIndex] == (WatchPtr)idPtr->info)
			break;

	//--------------------------------------------------------
	// The id no longer points to a watch in the watch list...
	idPtr->info = NULL;
	numWatches--;

	//-------------------------------------
	// Fill in the gap in the watch list...
	for (long i = removeIndex; removeIndex < numWatches; removeIndex++) {
		watches[i].idPtr = watches[i + 1].idPtr;
		watches[i].store = watches[i + 1].store;
		watches[i].breakOnStore = watches[i + 1].breakOnStore;
		watches[i].fetch = watches[i + 1].fetch;
		watches[i].breakOnFetch = watches[i + 1].breakOnFetch;
		watches[i].idPtr->info = (char*)&watches[i];
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
		

//---------------------------------------------------------------------------
		

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//***************************************************************************
// BREAK POINT MANAGER class
//***************************************************************************

void* BreakPointManager::operator new (size_t mySize) {

	void *result = ABLStackMallocCallback(mySize);
	return(result);
}

//---------------------------------------------------------------------------

void BreakPointManager::operator delete (void* us) {

	ABLStackFreeCallback(us);
}

//---------------------------------------------------------------------------

long BreakPointManager::init (long max) {

	maxBreakPoints = max;
	numBreakPoints = 0;

	breakPoints = (long*)ABLStackMallocCallback(max * sizeof(long));
	if (!breakPoints)
		return(-1);

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

void BreakPointManager::destroy (void) {

	if (breakPoints) {
		ABLStackFreeCallback(breakPoints);
		breakPoints = NULL;
	}

	maxBreakPoints = 0;
	numBreakPoints = 0;
}

//---------------------------------------------------------------------------

long BreakPointManager::add (long lineNumber) {

	//----------------------------------------------------------------
	// This does not check to make sure the line number is within
	// the source code's range--if it isn't, the break is simply never
	// hit...

	if (numBreakPoints == maxBreakPoints)
		return(1);
	else if (lineNumber <= 0)
		return(2);
	else {
		//------------------------------------------------
		// Insert it into the list (in ascending order)...
		long insertPoint = 0;
		for (insertPoint = 0; insertPoint < numBreakPoints; insertPoint++) {
			if (lineNumber == breakPoints[insertPoint])
				return(ABL_NO_ERR);
			else if (lineNumber < breakPoints[insertPoint])
				break;
		}
		for (long i = insertPoint; i < numBreakPoints; i++)
			breakPoints[i + 1] = breakPoints[i];
		breakPoints[insertPoint] = lineNumber;
		numBreakPoints++;
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

long BreakPointManager::remove (long lineNumber) {

	long index;
	for (index = 0; index < numBreakPoints; index++)
		if (lineNumber == breakPoints[index])
			break;

	numBreakPoints--;
	
	//------------------
	// Shift 'em down...
	for (long i = index; i < numBreakPoints; i++)
		breakPoints[i] = breakPoints[i + 1];

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

bool BreakPointManager::isBreakPoint (long lineNumber) {

	if (numBreakPoints > 0) {
		for (long i = 0; i < numBreakPoints; i++)
			if (lineNumber == breakPoints[i])
				return(true);
	}
	return(false);
}

//---------------------------------------------------------------------------

//***************************************************************************
// DEBUGGER class
//***************************************************************************

void* Debugger::operator new (size_t mySize) {

	void *result = ABLStackMallocCallback(mySize);
	return(result);
}

//---------------------------------------------------------------------------

void Debugger::operator delete (void* us) {

	ABLStackFreeCallback(us);
}

//---------------------------------------------------------------------------

long Debugger::init (void (*callback)(const char* s), ABLModulePtr _module) {

	printCallback = callback;
	module = _module;
	
	if (module) {
		watchManager = module->getWatchManager();
		breakPointManager = module->getBreakPointManager();
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

void Debugger::destroy (void) {

}

//---------------------------------------------------------------------------

long Debugger::print (const char* s) {

	if (printCallback)
		(*printCallback)(s);
	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

void Debugger::setModule (ABLModulePtr _module) {

	module = _module;
	breakPointManager = module->getBreakPointManager();
	watchManager = module->getWatchManager();
	step = module->getStep();
	trace = traceEntry = traceExit = module->getTrace();
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void Debugger::sprintStatement (char* dest) {

	//---------------------------------------------------------------------
	// First, rebuild the the current statement from the module code. Then,
	// spit it out as we do so...
	bool done = false;
	char* cp = statementStartPtr;
	
	do {
		TokenCodeType token = (TokenCodeType)*cp;
		cp++;
		switch (token) {
			case TKN_STATEMENT_MARKER:
				done = true;
				break;
			case TKN_SEMICOLON:
			case TKN_END_IF:
			case TKN_END_WHILE:
			case TKN_END_FOR:
			case TKN_END_FUNCTION:
			case TKN_END_MODULE:
			case TKN_END_FSM:
			case TKN_END_LIBRARY:
			case TKN_END_CASE:
			case TKN_END_SWITCH:
			case TKN_END_ORDER:
			case TKN_END_STATE:
			case TKN_THEN:
			//case TKN_UNTIL:
				done = true;
				//--------------------------
				// Do NOT want break here...
			default:
				switch (token) {
					case TKN_ADDRESS_MARKER:
						cp += sizeof(Address);
						break;
					case TKN_IDENTIFIER:
					case TKN_NUMBER:
					case TKN_STRING: {
						SymTableNodePtr symbol = *((SymTableNodePtr*)cp);
						strcat(dest, " ");
						strcat(dest, symbol->name);
						cp += sizeof(SymTableNodePtr);
						}
						break;
					default:
						strcat(dest, " ");
						strcat(dest, TokenStrings[token]);
						break;
				}
				break;
		}
	} while (!done);
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void Debugger::sprintDataValue (char* dest, StackItemPtr data, TypePtr dataType) {

	if ((dataType->form == FRM_ENUM) && (dataType != BooleanTypePtr))
		dataType = IntegerTypePtr;

	if (dataType == IntegerTypePtr)
		sprintf(dest, "%d", data->integer);
	else if (dataType == RealTypePtr)
		sprintf(dest, "%0.6f", data->real);
	else if (dataType == BooleanTypePtr)
		sprintf(dest, "%s", (data->integer == 1) ? "true" : "false");
	else if (dataType == CharTypePtr)
		sprintf(dest, "%c", data->byte);
	else if (dataType->form == FRM_ARRAY) {
		if (dataType->info.array.elementTypePtr == CharTypePtr) {
			// PRINT CHAR ARRAY HERE...
			sprintf(dest, "CHAR ARRAY");
		}
		else {
			// PRINT ARRAY HERE...
			sprintf(dest, "ARRAY");
		}
	}
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

long Debugger::traceStatementExecution (void) {

	bool halt = step;
	//--------------------------------------
	// Do we have a breakpoint on this line?
	if (breakPointManager) {
		if (breakPointManager->isBreakPoint(execLineNumber)) {
			sprintf(message, "HIT BP: (%d) %s [%d]", module->getId(), module->getName(), execLineNumber);
			print(message);
			halt = true;
		}
	}


	//------------------------------------------------------------------
	// If we've hit a breakpoint or are currently halted due to
	// some other debugging thingy, wait for another debugger command...
	if (halt)
		debugMode();

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

long Debugger::traceRoutineEntry (SymTableNodePtr idPtr) {

	if (traceEntry) {
		sprintf(message, "ENTER (%d) %s:%s", module->getId(), module->getName(), idPtr->name);
		print(message);
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

long Debugger::traceRoutineExit (SymTableNodePtr idPtr) {

	if (traceExit) {
		sprintf(message, "EXIT (%d) %s:%s", module->getId(), module->getName(), idPtr->name);
		print(message);
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

long Debugger::traceDataStore (SymTableNodePtr id, TypePtr idType, StackItemPtr target, TypePtr targetType) {

	//SymTableNodePtr idPtr = debugModule->findSymbol(strParam1);

	if (id->info && ((WatchPtr)id->info)->store) {
		char valString[255];
		sprintDataValue(valString, target, targetType);
		if (idType->form == FRM_ARRAY)
			sprintf(message, "STORE: (%d) %s [%d] -> %s[#] = %s\n", module->getId(), module->getName(), execLineNumber, id->name, valString);
		//else if (idType->form == FRM_RECORD)
		else
			sprintf(message, "STORE: (%d) %s [%d] -> %s = %s\n", module->getId(), module->getName(), execLineNumber, id->name, valString);
		print(message);
		if (((WatchPtr)id->info)->breakOnStore)
			debugMode();
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

long Debugger::traceDataFetch (SymTableNodePtr id, TypePtr idType, StackItemPtr data) {

	TypePtr idTypePtr = id->typePtr;
	if (id->info && ((WatchPtr)id->info)->fetch) {
		char valString[255];
		sprintDataValue(valString, data, idType);
		if (idTypePtr->form == FRM_ARRAY)
			sprintf(message, "FETCH: (%d) %s [%d] - %s[#] = %s\n", module->getId(), module->getName(), execLineNumber, id->name, valString);
		//else if (idTypePtr->form == FRM_RECORD)
		else
			sprintf(message, "FETCH: (%d) %s [%d] - %s = %s\n", module->getId(), module->getName(), execLineNumber, id->name, valString);
		print(message);
		if (((WatchPtr)id->info)->breakOnFetch)
			debugMode();
	}

	return(ABL_NO_ERR);
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void Debugger::debugMode (void) {

	//--------------------------------------------------------------------
	// Some assumptions: this will never be called during a smacker movie.

	//-------------------------------------------------------------------------------
	// When we enter debug mode, we grab control of all message handling from windows
	// until we exit ABL debug mode. This way, the ABL system is preserved for
	// debugging...
	debugModule = module;
	
	message[0] = '\0';
	sprintStatement(message);
	print(message);

}

//---------------------------------------------------------------------------

//***************************************************************************

