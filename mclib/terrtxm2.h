//---------------------------------------------------------------------------
//
// TerrTxm2.h -- File contains class definitions for the Terrain Textures
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef TERRTXM2_H
#define TERRTXM2_H
//---------------------------------------------------------------------------
// Include Files
#ifndef QUAD_H
#include"quad.h"
#endif

#ifndef TXMMGR_H
#include"txmmgr.h"
#endif

#ifndef INIFILE_H
#include"inifile.h"
#endif

//---------------------------------------------------------------------------
// Macro Definitions
#ifndef NO_ERR
#define NO_ERR		0
#endif

#define MAX_WATER_DETAIL_TEXTURES	256

#define TOTAL_COLORMAP_TYPES		5
//---------------------------------------------------------------------------
// Class Definitions
typedef struct _ColorMapTextures
{
	DWORD 		mcTextureNodeIndex;
} ColorMapTextures;

typedef struct _ColorMapRAM
{
	MemoryPtr 	ourRAM;
} ColorMapRAM;

class TerrainColorMap
{
	//Data Members
	//-------------
	protected:
		MemoryPtr				ColorMap;
		
		DWORD					numTextures;
		
		float					numTexturesAcross;
		float					fractionPerTexture;
		
		ColorMapTextures		*textures;
		ColorMapRAM				*txmRAM;
		
		UserHeapPtr				colorMapHeap;
		UserHeapPtr				colorMapRAMHeap;
		
		MemoryPtr				detailTextureRAM;
		DWORD					detailTextureNodeIndex;
		float					detailTextureTilingFactor;
		
		MemoryPtr				waterTextureRAM;
		DWORD					waterTextureNodeIndex;
		float					waterTextureTilingFactor;
		
		DWORD					numWaterDetailFrames;
		DWORD					waterDetailNodeIndex[MAX_WATER_DETAIL_TEXTURES];
		float					waterDetailFrameRate;
		float					waterDetailTilingFactor;

		static DWORD			terrainTypeIDs[ TOTAL_COLORMAP_TYPES ];
		
	public:
	
		bool					colorMapStarted;
		
		float					hGauss;
		float					roughDistance;

	//Member Functions
	//-----------------
	protected:

	public:
	
		void init (void);

		TerrainColorMap (void)
		{
			init();
		}

		void destroy (void);

		~TerrainColorMap (void)
		{
			destroy();
		}

		long init (char *fileName);

		void getColorMapData (MemoryPtr ourRAM, long index, long width);
				
		DWORD getTextureHandle (VertexPtr vMin, VertexPtr vMax, TerrainUVData *uvData);

		DWORD getDetailHandle (void)
		{
			mcTextureManager->get_gosTextureHandle(detailTextureNodeIndex);
			return (detailTextureNodeIndex);
		}

		DWORD getWaterTextureHandle (void)
		{
			mcTextureManager->get_gosTextureHandle(waterTextureNodeIndex);
			return waterTextureNodeIndex;
		}

		DWORD getWaterDetailHandle (long frameNum)
		{
			if ((frameNum >= 0) && (frameNum < (long)numWaterDetailFrames))
			{
				mcTextureManager->get_gosTextureHandle(waterDetailNodeIndex[frameNum]);
				return waterDetailNodeIndex[frameNum];
			}
			else
				return 0xffffffff;
		}

		DWORD getWaterDetailNumFrames (void)
		{
			return numWaterDetailFrames;
		}
		
		float getWaterDetailFrameRate (void)
		{
			return waterDetailFrameRate;
		}

		float getDetailTilingFactor (void)
		{
			return detailTextureTilingFactor;
		}

		float getWaterTextureTilingFactor(void)
		{
			return waterTextureTilingFactor;
		}

		float getWaterDetailTilingFactor(void)
		{
			return waterDetailTilingFactor;
		}
		

		long saveTilingFactors(FitIniFile *fitFile);
		
		void resetWaterDetailTextures (const char *fileName);
		
		
		void burnInShadows (bool doBumpPass = true, const char * fileName = NULL);
		

};

typedef TerrainColorMap *TerrainColorMapPtr;
//---------------------------------------------------------------------------
#endif

