//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include<stdio.h>

#ifndef FILE_H
#include"file.h"
#endif

#include"vfx.h"

#include<string.h>
#include<gameos.hpp>

//
//
// Number of colors listed in the AlphaPal.ini file (>255 are special colors)
//
//
#define NUM_ALPHACOLORS 280			// (One+last color listed)

//
// Table used for alpha effects
//  Low byte  = Background
//  High byte = Sprite
//
char AlphaTable[NUM_ALPHACOLORS*256];
//
// Flag set to 1 when an alpha pixel is used
//
char SpecialColor[NUM_ALPHACOLORS];

enum { R, G, B, SourceAlpha, DestAlpha };

char *g_logistic_fadetable = &AlphaTable[256*256];
char *g_logistic_bluefade = &AlphaTable[267*256];
char *g_logistic_dlgfade = &AlphaTable[268*256];

