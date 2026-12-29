//-------------------------------------------------
//
// Generic Image Resize code.
//
// Used to refractalize the terrain.
//
// Based on Graphics Gems III General Filtered Image Rescaling
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef RESIZEIMAGE_H
#define RESIZEIMAGE_H

#ifndef DSTD_H
#include"dstd.h"
#endif

#include "platform_stdlib.h" // alloca
#include<memory.h>
#include<math.h>

#define BLACK_PIXEL 0.0f
#define WHITE_PIXEL	255.0f
#define RESIZE_PI	3.1415926

typedef struct {
	long 	xSize;
	long 	ySize;
	float 	*data;
} Image;

//Filters

#define filterSupport 	(1.0)
#define boxSupport 		(0.5)
#define triangleSupport (1.0)
#define bellSupport		(1.5)
#define bSplineSupport	(2.0)
#define Lanczos3Support (3.0)
#define MitchellSupport	(2.0)

typedef struct {
	long pixel;
	double weight;
} CONTRIB;

typedef struct {
	long n;
	CONTRIB *p;
} CLIST;

CLIST *contrib;

//----------------------------------------------------------------------------
#endif

