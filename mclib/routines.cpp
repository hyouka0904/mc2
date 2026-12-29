//
//
// Faster versions of common routines
//
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include<gameos.hpp>
#include<stdlib.h>
//sebi
#include "platform_windows.h"

void memclear(void *Dest,int Length);
void memfill(void *Dest,int Length);









//
// Instead of using memset(x,0,x) - use this function
//
void memclear(void *Dest,int Len)
{
    memset(Dest, 0, Len);
};





//
// Instead of using memset(x,0xff,x) - use this function
//
void memfill(void *Dest,int Len)
{
    memset(Dest, 0xff, Len);
};

//---------------------------------------------------------------------------
// Random Number Functions
long RandomNumber (long range)
{
    //sebi
	//gosASSERT(RAND_MAX==(1<<15)-1 );		// This is always TRUE in VC

    // Original bug: Turret::handleWeaponFire asks for RandomNumber(0) (zero z miss offset)
    // on network clients, a division by zero.
    if (range == 0)
        return 0;
    return gos_rand()%range;
}

//---------------------------------------------------------------------------
bool RollDice (long percent)
{
	// gos_rand() is 0..32767 like the original VC rand(); the C library rand()
	// may be much larger (Linux: 0..2^31-1), which made every roll fail.
	return (((gos_rand()*100)>>15) < percent);			// Optimized the % out
}







