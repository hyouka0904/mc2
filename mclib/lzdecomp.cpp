//--------------------------------------------------------------------------
// LZ Decompress Routine
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

//---------------------------------------------------------------------------
// Static Globals

#define HASH_CLEAR		256               //clear hash table command code
#define HASH_EOF        257               //End Of Data command code
#define HASH_FREE       258               //First Hash Table Chain Offset Value

#define BASE_BITS       9
#define MAX_BIT_INDEX   (1 << BASE_BITS)
#define NO_RAM_FOR_LZ_DECOMP	0xCBCB0002

#ifndef NULL
#define NULL			0
#endif

#include <zlib.h>

typedef unsigned char* MemoryPtr;


#include"gameos.hpp"

//-------------------------------------------------------------------------------
// LZ DeCompress Routine
// Takes a pointer to dest buffer, a pointer to source buffer and len of source.
// returns length of decompressed image.
size_t LZDecomp (MemoryPtr dest, MemoryPtr src, size_t srcLen)
{
    const int CHUNK = 16384;
    int ret;
    unsigned have;
    z_stream strm;
    unsigned char in[CHUNK];
    unsigned char out[CHUNK];

    /* allocate inflate state */
    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;
    strm.avail_in = 0;
    strm.next_in = Z_NULL;
    ret = inflateInit(&strm);
    if (ret != Z_OK)
        return 0;

    size_t len_left = srcLen;
    MemoryPtr dataptr = src;
    size_t out_size = 0;
    do {

        strm.avail_in = len_left>CHUNK ? CHUNK : len_left;
        memcpy(in, dataptr, strm.avail_in);
        dataptr += strm.avail_in;
		len_left -= strm.avail_in;

        if (strm.avail_in == 0)
            break;
        strm.next_in = in;

        do {
            strm.avail_out = CHUNK;
            strm.next_out = out;

            ret = inflate(&strm, Z_NO_FLUSH);
            gosASSERT(ret != Z_STREAM_ERROR);  /* state not clobbered */
            switch (ret) {
                case Z_NEED_DICT:
                    ret = Z_DATA_ERROR;     /* and fall through */
                case Z_DATA_ERROR:
                case Z_MEM_ERROR:
                        (void)inflateEnd(&strm);
                    return 0;
            }

            have = CHUNK - strm.avail_out;
            memcpy(dest, out, have);
            dest += have;
            out_size += have;

        } while (strm.avail_out == 0);
        /* done when inflate() says it's done */
    } while (ret != Z_STREAM_END);

    /* clean up and return */
    (void)inflateEnd(&strm);
    return ret == Z_STREAM_END ? out_size : 0;
}

//---------------------------------------------------------------------------
// The original game's LZ (LZW: 9 to 12 bit codes, least significant bit
// first, 256 clears the table, 257 ends the data). The data of this port is
// zlib, but a few files were copied from the original game unconverted
// (data/sound/noise.pak, the radio static). Same steps as the original
// assembly above; it also stops at the end of dest and of src.
size_t LZDecompOriginal (MemoryPtr dest, size_t destLen, const unsigned char* src, size_t srcLen)
{
	const unsigned kMaxCodes = 1u << 12;
	static unsigned short chain[1u << 12];
	static unsigned char suffix[1u << 12];
	unsigned char stack[1u << 12];

	unsigned width = BASE_BITS;
	unsigned mask = MAX_BIT_INDEX - 1;
	unsigned maxIndex = MAX_BIT_INDEX;
	unsigned freeIndex = HASH_FREE;
	unsigned oldChain = 0;
	unsigned char oldSuffix = 0;
	size_t bitPos = 0;
	size_t out = 0;

	// next code, or -1 past the end of src
	auto readCode = [&] () -> long {
		if (bitPos + width > srcLen * 8)
			return -1;
		unsigned long v = 0;
		const size_t first = bitPos >> 3;
		for (size_t b = 0; (b < 3) && (first + b < srcLen); b++)
			v |= (unsigned long)src[first + b] << (8 * b);
		const long code = (long)((v >> (bitPos & 7)) & mask);
		bitPos += width;
		return code;
	};

	for (;;) {
		long code = readCode();
		if ((code < 0) || (code == HASH_EOF))
			break;
		if (code == HASH_CLEAR) {
			width = BASE_BITS;
			mask = MAX_BIT_INDEX - 1;
			maxIndex = MAX_BIT_INDEX;
			freeIndex = HASH_FREE;
			code = readCode();
			if ((code < 0) || (code == HASH_EOF) || (out >= destLen))
				break;
			oldChain = (unsigned)code;
			oldSuffix = (unsigned char)code;
			dest[out++] = oldSuffix;
			continue;
		}
		// walk the chain back to its first character
		unsigned depth = 0;
		unsigned c = (unsigned)code;
		if (c >= freeIndex) {
			// not in the table yet: the previous string and its first character
			if (c > freeIndex || c >= kMaxCodes)
				break;
			stack[depth++] = oldSuffix;
			chain[c] = (unsigned short)oldChain;
			suffix[c] = oldSuffix;
			c = oldChain;
		}
		while (c >= 256) {
			if (depth >= sizeof(stack) || c >= kMaxCodes)
				return out;
			stack[depth++] = suffix[c];
			c = chain[c];
		}
		oldSuffix = (unsigned char)c;
		if (depth >= sizeof(stack))
			break;
		stack[depth++] = oldSuffix;
		if (out + depth > destLen)
			break;
		while (depth)
			dest[out++] = stack[--depth];

		// add the previous string plus this one's first character
		if (freeIndex < kMaxCodes) {
			chain[freeIndex] = (unsigned short)oldChain;
			suffix[freeIndex] = oldSuffix;
		}
		freeIndex++;
		oldChain = (unsigned)code;
		if ((freeIndex >= maxIndex) && (width < 12)) {
			width++;
			mask = mask * 2 + 1;
			maxIndex *= 2;
		}
	}
	return out;
}
