//===========================================================================//
// File:	angle.cc                                                         //
// Contents: Implementation details for angle classes                        //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"stuffheaders.hpp"

//
//#############################################################################
//#############################################################################
//
Scalar
	Radian::Normalize(Scalar Value)
{
	Scalar temp = static_cast<Scalar>(fmod(Value,Two_Pi));
	if (temp > Pi)
	{
		temp -= Two_Pi;
	}
	else if (temp <= -Pi)
	{
		temp += Two_Pi;
	}
	return temp;
}

//
//#############################################################################
//#############################################################################
//
#if !defined(Spew)
	void
		Spew(
			const char* group,
			const Radian& angle
		)
	{
		Check_Object(&angle);
		SPEW((group, "%f rad+", angle.angle));
	}

	//
	//#############################################################################
	//#############################################################################
	//
	void
		Spew(
			const char* group,
			const Degree& angle
		)
	{
		Check_Object(&angle);
		SPEW((group, "%f deg+", angle.angle));
	}

	//
	//#############################################################################
	//#############################################################################
	//
	void
		Spew(
			const char* group,
			const SinCosPair& angle
		)
	{
		Check_Object(&angle);
		SPEW((group, "{%f,%f}+", angle.cosine, angle.sine));
	}
#endif
