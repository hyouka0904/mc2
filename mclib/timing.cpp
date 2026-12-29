//******************************************************************************************
//	timing.cpp - This file contains the declarations for the timing variables
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//----------------------------------------------------------------------------------
// Include Files
#ifndef TIMING_H
#include"timing.h"
#endif

#include"platform_windows.h"

#include<math.h>

//----------------------------------------------------------------------------------
long	turn = 0;
float	frameLength = 0.05f;
float	scenarioTime = 0.0;
DWORD	LastTimeGetTime = 0;
bool dynamicFrameTiming = TRUE;

const char *monthName[12] = 
{
	"Jan",
	"Feb",
	"Mar",
	"Apr",
	"May",
	"Jun",
	"Jul",
	"Aug",
	"Sep",
	"Oct",
	"Nov",
	"Dec"
};

//----------------------------------------------------------------------------------
