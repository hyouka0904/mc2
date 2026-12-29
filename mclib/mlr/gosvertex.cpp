//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"mlrheaders.hpp"

Scalar
	GOSVertex::farClipReciprocal;

Scalar
	ViewportScalars::MulX,
	ViewportScalars::MulY,
	ViewportScalars::AddX,
	ViewportScalars::AddY;

	BYTE GOSVertex::fogTable[Limits::Max_Number_Of_FogStates][1024];

//#############################################################################
//############################    GOSVertex   #################################
//#############################################################################

GOSVertex::GOSVertex()
{
	x = 0.0f;
	y = 0.0f;
	z = 0.0f;
	rhw = 1.0f;

	argb = 0xffffffff;

	u = 0.0f;
	v = 0.0f;

	frgb = 0xffffffff;
}

