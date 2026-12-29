//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#pragma once
#define MLR_MLRTEXTUREPOOL_HPP

#if !defined(MLR_MLR_HPP)
#include<mlr/mlr.hpp>
#endif

#if !defined(MLR_GOSIMAGEPOOL_HPP)
#include<mlr/gosimagepool.hpp>
#endif

namespace MidLevelRenderer {

	class MLRTexturePool:
		public Stuff::RegisteredClass

	{
	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Initialization
	//
	public:
		static void
			InitializeClass();
		static void
			TerminateClass();
		static ClassData
			*DefaultData;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Constructors/Destructors
	//
	protected:
		MLRTexturePool(Stuff::MemoryStream *stream);

	public:
	//	insDep == nr of lower bits used for image instancing
		MLRTexturePool(GOSImagePool *image_pool, int insDep=3);

		~MLRTexturePool();

		void
			Save(Stuff::MemoryStream *stream);

		MLRTexture*
			Add(const char *textureName, int instance=0);

		unsigned
			LoadImages();

		MLRTexture*
			operator() (const char *name, int=0);

		MLRTexture*
			operator[] (int index)
				{ Check_Object(this); Verify(index-1 < MLRState::TextureMask); return textureArray[index-1]; }

		MLRTexture*
			operator[] (const MLRState *state)
				{ Check_Object(this); return textureArray[state->GetTextureHandle()-1]; }

		GOSImage*
			GetImage(const char* imageName)
				{ Check_Object(this); return imagePool->GetImage(imageName);	}

		static MLRTexturePool
			*Instance;

	//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
	// Testing
	//
	public:
		void
			TestInstance() const
				{}

	protected:
		bool
			unLoadedImages;

		int	instanceDepth, // bits used for image instancing
			instanceMax; // max for image instancing

		int	handleDepth, // bits used for image instancing
			handleMax; // max for image instancing

		int lastHandle;
		int storedTextures;
		
		Stuff::StaticArrayOf<MLRTexture*, MLRState::TextureMask+1> textureArray;

		int *freeHandle;
		int firstFreeHandle;
		int lastFreeHandle;

		GOSImagePool
			*imagePool;
	};

}
