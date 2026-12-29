//---------------------------------------------------------------------------
//
// cident.h - This file contains the class declarations for misc file stuff
//
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef CIDENT_H
#define CIDENT_H
//---------------------------------------------------------------------------
// Include files

#ifndef DSTD_H
#include"dstd.h"
#endif

#ifndef DIDENT_H
#include"dident.h"
#endif

#include "memfunc.h"
#include <string.h>
#include"platform_str.h"

//---------------------------------------------------------------------------
// Externs

//---------------------------------------------------------------------------

//--------------------------------------------------------------------------
class FullPathFileName
{
	//Data items...
	//-------------

	private:

	protected:

		char *fullName;

	public:

	//Member functions...
	//-------------------

	private:

	protected:

	public:

		void init (void)
		{
			fullName = NULL;
		}

		void init (const char *dir_path, const char *name, const char *ext, bool do_not_make_lower = false);

		FullPathFileName (void)
		{
			init();
		}

		FullPathFileName (const char *dir_path, const char *name, const char *ext, bool do_not_make_lower = false)
		{
			init();
			init(dir_path, name, ext, do_not_make_lower);
		}

		inline operator const char * (void) const 
		{
			return fullName;
		}

		void destroy (void);

		~FullPathFileName (void);
};

//---------------------------------------------------------------------------
#endif

//---------------------------------------------------------------------------
//
// Edit Log
//
// $Log$
//
//---------------------------------------------------------------------------
