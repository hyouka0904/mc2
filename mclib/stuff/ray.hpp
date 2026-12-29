//###########################################################################
//
// $Workfile:   RAY.HPP  $
//
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#pragma once

#include"stuff.hpp"
#include"point3d.hpp"
#include"unitvector.hpp"

namespace Stuff {

	class Plane;
	class Sphere;
	class OBB;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ Ray3D ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

	class Ray3D
		#if defined(_ARMOR)
			: public Stuff::Signature
		#endif
	{
	 public:
		Point3D
			origin;
		UnitVector3D
			direction;

		Ray3D()
			{}
		Ray3D(
			const Point3D &origin,
			const UnitVector3D &direction
		):
			origin(origin),
			direction(direction)
				{}

		//
		// Ray3D projection functions
		//
		void
			Project(
				Scalar length,
				Point3D *result
			)
				{
					Check_Object(this); Check_Object(result);
					Vector3D temp; temp.Multiply(direction,length);
					result->Add(origin,temp);
				}

		//
		// Ray3D intersection functions
		//
		Scalar
			GetDistanceTo(
				const Plane &plane,
				Scalar *product
			) const;
		Scalar
			GetDistanceTo(const OBB &obb) const;

		//
		// Test support
		//
		void
			TestInstance() const
				{}
	};

}
