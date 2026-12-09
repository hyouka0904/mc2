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

#ifndef LINUX_BUILD

struct HashStruct
{
	unsigned short Chain;
	unsigned char Suffix;
};

typedef HashStruct *HashStructPtr;
	
HashStructPtr	LZOldChain = NULL;			//Old Chain Value Found
HashStructPtr	LZChain = NULL;				//Current Chain Value Found 
unsigned long	LZMaxIndex = 0;				//Max index value in Hash Table
unsigned long	LZCodeMask = 0;
unsigned long	LZFreeIndex = 0;			//Current Free index into Hash Table
MemoryPtr		LZSrcBufEnd = NULL;			//ptr to 3rd from last byte in src buffer
MemoryPtr		LZOrigDOSBuf = NULL;		//original offset to start of src buffer
char			LZHashBuffer[16384];
char			LZOldSuffix = 0;			//Current Suffix Value found


//-----------------------------

//-------------------------------------------------------------------------------
// LZ DeCompress Routine
// Takes a pointer to dest buffer, a pointer to source buffer and len of source.
// returns length of decompressed image.
long LZDecomp (MemoryPtr dest, MemoryPtr src, unsigned long srcLen)
{
	long result = 0;
	
	__asm
	{
		mov		esi,src
		mov		ebx,srcLen

		mov		edi,dest
		xor		eax,eax

		xor		ecx,ecx							// CH and CL used
		lea		ebx,[ebx+esi-3]

		mov		LZOldChain,eax
		mov		LZSrcBufEnd,ebx

		mov		LZChain,eax
		mov		LZMaxIndex,eax

		mov		LZCodeMask,eax
		mov		LZFreeIndex,eax
	
		mov		LZCodeMask,MAX_BIT_INDEX-1
		mov		LZMaxIndex,MAX_BIT_INDEX		//max index for 9 bits == 512

		mov		LZFreeIndex,HASH_FREE			//set index to 258
		mov		LZOldSuffix,al

		mov		ch,BASE_BITS
		jmp		GetCode

//--------------------------------------------------------------------------
//                                                                          
// ClearHash restarts decompression assuming that it is starting from the   
//           beginning                                                      
//                                                                          
//--------------------------------------------------------------------------

ClearHash:
		mov		ch,BASE_BITS		        	//set up for nine bit codes
		mov		LZCodeMask,MAX_BIT_INDEX-1

		mov		LZMaxIndex,MAX_BIT_INDEX    	//max index for 9 bits == 512
		mov		LZFreeIndex,HASH_FREE       	//set index to 258
		
		cmp		esi,LZSrcBufEnd
	   	ja		error

		mov		eax,[esi+0]
		xor		ebx,ebx

		shr		eax,cl

		add		cl,ch
		mov		edx,LZCodeMask

		mov		bl,cl
		and   	cl,07h

		shr   	ebx,3
		and		eax,edx

		add		esi,ebx
		nop

		mov		LZOldChain,eax      	//previous Chain Offset.
		mov		LZOldSuffix,al

		mov		[edi],al
		inc		edi
//-------------------------------------------------------------------------
// ReadCode gets the next hash code (9 BITS) from LZDOSBuff
//         this WILL ReadFile more data if the buffer is empty
//-------------------------------------------------------------------------
GetCode:
		cmp		esi,LZSrcBufEnd
    	ja		error						// Read Passed End?

		mov		eax,[esi+0]
		xor		ebx,ebx

		shr		eax,cl

		add		cl,ch
		mov		edx,LZCodeMask

		mov		bl,cl
		and   	cl,07h

		shr   	ebx,3
		and		eax,edx

		add		esi,ebx
		nop

		cmp		eax,HASH_EOF
		je		eof

		cmp		eax,HASH_CLEAR         		//are we to clear out hash table?
		je		ClearHash
//---------------------------------------------------------------------------
//                                                                           
// Handle Chain acts on two types of Codes, A previously tabled one and a new
// one. On a previously tabled one, the chain value and suffix for that code 
// are preserved into OldSuffix and OldChain. The block operates on searching
// backward in the chains until a chain offset of 0-255 is found (meaning the
// terminal character has been reached.) Each character in the chain is saved
// on the stack.                                                             
//                                                                           
//---------------------------------------------------------------------------

//HandleChain:
		mov		edx,esp 		
		dec		esp

		mov		LZChain,eax        				//Save new chain as well
		lea		ebx, [LZHashBuffer+eax+eax*2]
		
		cmp		eax,LZFreeIndex					//is code in HASH TABLE already?
		jl		InTable      					//if yes, then process chain
	
		mov		al,LZOldSuffix					//get back the old suffix and plant it
		mov		[esp],al                   		//onto the stack for processing later
		dec		esp
		mov		[ebx+2],al				
		mov		eax,LZOldChain     				//get Old chain for creation of Old Chain
		mov		[ebx],ax
		lea		ebx, [LZHashBuffer+eax+eax*2]

InTable:
		test	ah,ah							//(ax<255) is current chain a character?  
		jz		ChainEnd   						//if yes, then begin Print out

		mov		al,[ebx+2]		 				//push suffix onto stack
		mov		[esp],al                   		//onto the stack for processing later

		dec		esp
		movzx	eax,word ptr [ebx]				//get chain to this code
		lea		ebx, [LZHashBuffer+eax+eax*2]
		jmp   InTable            				//and keep filling up
		
ChainEnd:
		mov		LZOldSuffix,al				//save last character in chain
		mov		[esp],al                   		//onto the stack for processing later

		sub		edx,esp 	
		mov		ebx,LZFreeIndex    				//get new code number index

send_bytes:
		mov		al,[esp]
		inc		esp

		mov		[edi],al
		inc		edi

		dec		edx
		jnz		send_bytes

//---------------------------------------------------------------------------
//                                                                           
// Here we add another chain to the hash table so that we continually use it 
// for more decompressions.                                                  
//                                                                           
//---------------------------------------------------------------------------

		mov		al,LZOldSuffix
		mov		edx,LZOldChain

		mov		byte ptr [LZHashBuffer+ebx+ebx*2+2],al
		mov		word ptr [LZHashBuffer+ebx+ebx*2],dx

		inc		ebx
		mov		eax,LZChain

		mov		LZFreeIndex,ebx
		mov		edx,LZMaxIndex

		mov		LZOldChain,eax
		cmp		ebx,edx

		jl    	GetCode

		cmp		ch,12
		je		GetCode

		inc		ch
		mov		ebx,LZCodeMask

		mov		eax,LZMaxIndex
		add		ebx,ebx

		add		eax,eax
		or		ebx,1

		mov		LZMaxIndex,eax
		mov		LZCodeMask,ebx

		jmp   	GetCode


error:
eof:
		sub		edi,dest
		mov		result,edi
	}
	return(result);
}
#else // LINUX_BUILD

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
#endif // LINUX_BUILD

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
