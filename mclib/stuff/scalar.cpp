//===========================================================================//
// File:	scalar.cpp                                                       //
// Contents: Base information used by all MUNGA source files                 //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"stuffheaders.hpp"

DWORD
	Stuff::Scaled_Float_To_Bits(float in, float min, float max, int bits)
{
	Verify(bits < 32);
	Verify(bits > 0);

	Verify(min < max);
	Verify(in <= max);
	Verify(in >= min);
	

	unsigned int biggest_number = (0xffffffff>>(32-bits));
	float local_in =  in - min;
	float range = (max-min);

	
	DWORD return_value = (DWORD)((local_in/range) * (float)biggest_number);
	
	Verify((DWORD)return_value >= 0x00000000);
	Verify((DWORD)return_value <= (DWORD)biggest_number);


	return return_value;

}

float
	Stuff::Scaled_Float_From_Bits(DWORD in, float min, float max, int bits)
{
	Verify(bits < 32);
	Verify(bits > 0);

	Verify(min < max);


	in &= (0xffffffff>>(32-bits));

	unsigned int biggest_number = (0xffffffff>>(32-bits));

	float ratio = in/(float)biggest_number;
	float range = (max-min);
	float return_value = (ratio * range)+min;


	return return_value;
}

DWORD
	Stuff::Scaled_Int_To_Bits(int in, int min, int max, int bits)
{

	Verify(bits < 32);
	Verify(bits > 0);

	Verify(min < max);
	Verify(in <= max);
	Verify(in >= min);

	unsigned int biggest_number = (0xffffffff>>(32-bits));
	int local_in =  in - min;
	int range = (max-min);

	
	DWORD return_value = (DWORD)(((float)local_in/(float)range) * (float)biggest_number);
	
	Verify((DWORD)return_value >= 0x00000000);
	Verify((DWORD)return_value < (DWORD)biggest_number);

	return return_value;

}

int
	Stuff::Scaled_Int_From_Bits(DWORD in, int min, int max, int bits)
{
	Verify(bits < 32);
	Verify(bits > 0);

	Verify(min < max);


	unsigned int biggest_number = (0xffffffff>>(32-bits));

	float ratio = (float)in/(float)biggest_number;
	int range = (max-min);
	int return_value = ((int)(ratio * (float)range))+min;

	return return_value;
}


