//---------------------------------------------------------------------------
//
// LZ Compress/Decompress Headers
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef LZ_H
#define LZ_H

//---------------------------------------------------------------------------
typedef unsigned char* MemoryPtr;
size_t LZDecomp (MemoryPtr dest, MemoryPtr src, size_t srcLen);
// The original game's LZ, for the few files never converted to zlib;
// returns the bytes written (at most destLen)
size_t LZDecompOriginal (MemoryPtr dest, size_t destLen, const unsigned char* src, size_t srcLen);
// level: zlib's 0-9, -1 its default (6); files keep the default, caches in
// memory take 1 (much faster, a little larger)
size_t LZCompress (MemoryPtr dest,  MemoryPtr src, size_t len, int level = -1);

//---------------------------------------------------------------------------
#endif
