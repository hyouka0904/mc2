//===========================================================================//
// File:	extntbox.hh                                                      //
// Contents: Interface specification of bounding box class                   //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#pragma once

#include"stuff.hpp"
#include"scalar.hpp"
#include"marray.hpp"
#include"plane.hpp"

namespace Stuff {class ExtentBox;}

#if !defined(Spew)
	void
		Spew(
			const char* group,
			const Stuff::ExtentBox& box
		);
#endif

namespace Stuff {

	class Vector3D;
	class Point3D;
	class NotationFile;
	class OBB;

	//~~~~~~~~~~~~~~~~~~~~~~~~~ ExtentBox ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

	class ExtentBox
	{
	 public:
		Scalar
			minX,
			maxX,
			minY,
			maxY,
			minZ,
			maxZ;

		ExtentBox() {}
		ExtentBox(
			const Vector3D &min,
			const Vector3D &max
		);
		ExtentBox(const ExtentBox &box);
		explicit ExtentBox(const OBB& obb);

		const Scalar&
			operator[](int index) const
				{Check_Object(this); return (&minX)[index];}
		Scalar&
			operator[](int index)
				{Check_Object(this); return (&minX)[index];}

		ExtentBox&
			Union(
				const ExtentBox &box_1,
				const ExtentBox &box_2
			);

		void
			TestInstance() const;
		static bool
			TestClass();
		#if !defined(Spew)
			friend void
				::Spew(
					const char* group,
					const ExtentBox& box
				);
		#endif
	};

	//~~~~~~~~~~~~~~~~~~~~~~~~~ ExtentBox functions ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

}

namespace MemoryStreamIO {

	inline Stuff::MemoryStream&
		Read(
			Stuff::MemoryStream* stream,
			Stuff::ExtentBox *output
		)
			{return stream->ReadBytes(output, sizeof(*output));}
	inline Stuff::MemoryStream&
		Write(
			Stuff::MemoryStream* stream,
			const Stuff::ExtentBox *input
		)
			{return stream->WriteBytes(input, sizeof(*input));}

}
