//---------------------------------------------------------------------------
//
// csvfile.h - This file contains the class declaration for the CSV Files
//
//				The CSV file is an Excel csv style file.
//
//	MechCommander 2
//
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#ifndef CSVFILE_H
#define CSVFILE_H
//---------------------------------------------------------------------------
// Include files

#ifndef DSTD_H
#include"dstd.h"
#endif

#ifndef DCSVFILE_H
#include"dcsvfile.h"
#endif

#ifndef FILE_H
#include"file.h"
#endif

//---------------------------------------------------------------------------
// Macro Definitions

//---------------------------------------------------------------------------
// Enums

//---------------------------------------------------------------------------
// Structs

//---------------------------------------------------------------------------
//									CSVFile
class CSVFile : public File
{
	// Data Members
	//--------------
	protected:
		DWORD totalRows;			//Number of ROWS CSV file has.
		DWORD totalCols;			//NUmber of COLS CSV file has.
		
		char dataBuffer[2048];

		// The last row seekRowCol read and where the next one starts:
		// reading cells row by row no longer reads the file from the top
		// for every cell
		DWORD cachedRow;
		unsigned long cachedNextRow;
		char cachedLine[2048];

	// Member Functions
	//------------------
	protected:
		long afterOpen (void);
		void atClose (void);
		
		long countRows (void);
		long countCols (void);
		
		long getNextWord (char *&line, char *buffer, unsigned long bufLen);

		float textToFloat (char *num);
		
		long textToLong (char *num);
		
		
		unsigned char textToUChar (char *num);

		bool booleanToLong (char *num);

		long copyString (char* dest, char *src, unsigned long bufLen);

	public:
		CSVFile (void);
		~CSVFile (void);

		virtual long open (const char* fName, FileMode _mode = READ, long numChildren = 50);
		virtual long open (FilePtr _parent, unsigned long fileSize, long numChildren = 50);
		
		virtual long create (char* fName);

		virtual void close (void);

		virtual FileClass getFileClass (void)
		{
			return CSVFILE;
		}

		long seekRowCol (DWORD row, DWORD col);
		
		long readFloat (DWORD row, DWORD col, float &value);
		
		long readBoolean (DWORD row, DWORD col, bool &value);
		long readInt (DWORD row, DWORD col, int &value);
		long readLong (DWORD row, DWORD col, long &value);
		
		
		long readUChar (DWORD row, DWORD col, unsigned char &value);
		
		long readString (DWORD row, DWORD col, char *result, unsigned long bufferSize);
};

//---------------------------------------------------------------------------
#endif
