//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#pragma once
#define MLR_MLRSHAPE_HPP

#if !defined(MLR_MLR_HPP)
#include<mlr/mlr.hpp>
#endif

#if !defined(MLR_MLRPRIMITIVE_HPP)
#include<mlr/mlrprimitivebase.hpp>
#endif

#if !defined(MLR_MLRLIGHT_HPP)
#include<mlr/mlrlight.hpp>
#endif

#if !defined(MLR_GOSVERTEXPOOL_HPP)
#include<mlr/gosvertexpool.hpp>
#endif

namespace MidLevelRenderer {

	class MLRPrimitiveBase;

	class MLRClipper;

	//##########################################################################
	//##########################    MLRShape    ################################
	//##########################################################################
	// This class is a container for MLRPrimitve's. A shape has a Matrix and is
	// attached to the hierarchy

	class MLRShape :
		public Stuff::Plug
	{
		friend class MLRClipper;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Initialization
	//
	public:
		static void
			InitializeClass();
		static void
			TerminateClass();

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Constructors/Destructors
	//
	protected:
		MLRShape(
			Stuff::MemoryStream *stream,
			int version
		);
		~MLRShape();

	public:
		MLRShape(int);

		static MLRShape*
			Make(
				Stuff::MemoryStream *stream,
				int version
			);

		void
			Save(Stuff::MemoryStream *stream);

	public:
		MLRPrimitiveBase* Find (int);
		int Find (MLRPrimitiveBase*);

	// returns the number of primitives in the container
		int GetNum ()
			{ Check_Object(this); return numPrimitives; };

	// is to call at begin of every frame 
		void	InitializePrimitives(unsigned char, const MLRState& master, int=0);

	// clips the geometry and fills the data into the vertex pool
	// the clipping states defines the planes against the shape might have be culled
	//	now done only on primitive level - int	Clip(MLRClippingState, GOSVertexPool*);

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Class Data Support
	//
	public:
		static ClassData
			*DefaultData;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Reference counting
	//
	public:
		void
			AttachReference()
				{Check_Object(this); ++referenceCount;}
		void
			DetachReference()
				{
					Check_Object(this); Verify(referenceCount > 0);
					if ((--referenceCount) == 0)
					{
						Unregister_Object(this);
						delete this;
					}
				}

	protected:
		int
			referenceCount;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Testing
	//
	public:
		void
			TestInstance() const
				{};
		virtual int
			GetSize()
		{
			Check_Object(this); 
			int ret = (int)allPrimitives.GetSize();

			return ret;
		}

	protected:

//		void

//		void

		Stuff::DynamicArrayOf<MLRPrimitiveBase*>
			allPrimitives;

		const Stuff::LinearMatrix4D
			*worldToShape;

		Stuff::Matrix4D
			shapeToClipMatrix;

	private:
		int	numPrimitives;
	};

}
