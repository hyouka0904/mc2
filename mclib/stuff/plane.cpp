//===========================================================================//
// File:	plane.cc                                                         //
// Contents: Implementation details for the plane class                      //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#include"stuffheaders.hpp"

//
//#############################################################################
//#############################################################################
//
void
	Plane::BuildPlane(
		const Point3D& p0,
		const Point3D& p1,
		const Point3D& p2
	)
{
	Vector3D v1,v2;
	v1.Subtract(p1, p0);
	v2.Subtract(p2, p1);
	
	Vector3D axis;
	axis.Cross(v1, v2);
	Verify(!Small_Enough(axis.GetLength()));
	normal = axis;
	offset = normal * p0;
	#if defined(_ARMOR)
		Scalar offset2 = normal * p1;
		Scalar offset3 = normal * p2;

		//
		//----------------------------------------------------------------
		// occasionaly the offset becomes large and the triangle is small
		// this way we still maintain proof up to 1e-4 of the offset value
		//----------------------------------------------------------------
		//
		Verify(Close_Enough(
			offset,
			offset2,
			Fabs(offset+offset2) > 200.0f
				? SMALL*Fabs(offset+offset2)/200.0f
				: SMALL
		));
		Verify(Close_Enough(
			offset,
			offset3,
			Fabs(offset+offset3) > 200.0f
				? SMALL*Fabs(offset+offset3)/200.0f
				: SMALL
		));
	#endif
}

//
//#############################################################################
//#############################################################################
//
Plane&
	Plane::Multiply(
		const Plane &p,
		const LinearMatrix4D &m
	)
{
	Check_Pointer(this);
	Check_Object(&p);
	Check_Object(&m);
	Verify(this != &p);

	normal.x = p.normal.x*m(0,0) + p.normal.y*m(1,0) + p.normal.z*m(2,0);
	normal.y = p.normal.x*m(0,1) + p.normal.y*m(1,1) + p.normal.z*m(2,1);
	normal.z = p.normal.x*m(0,2) + p.normal.y*m(1,2) + p.normal.z*m(2,2);
	offset =
		normal.x*m(3,0) + normal.y*m(3,1) + normal.z*m(3,2) + p.offset;

	return *this;
}

//
//#############################################################################
//#############################################################################
//
#if !defined(Spew)
	void
		Spew(
			const char* group,
			const Plane& plane
		)
	{
		Check_Object(&plane);
		SPEW((group, "\n\tPlane Normal: +"));
		Spew(group, plane.normal);
		SPEW((group, "\tOffset: %f+", plane.offset));
	}
#endif

