#pragma once
#include"gameos.hpp"
//===========================================================================//
// File:	 ToolOS.hpp														 //
// Contents: External API not for Game use, but for tools					 //
//---------------------------------------------------------------------------//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//



//
// Returns the highest res timer possible (in seconds from start of game)
//
double __stdcall gos_GetHiResTime();



enum gosThreadPriority
{ 
	ThreadPri_Lowest=1,
	ThreadPri_BelowNormal=2,
	ThreadPri_Normal=3,
	ThreadPri_AboveNormal=4,
	ThreadPri_Highest=5
};

//
// Get the space available on the drive specified, either "x:" or "x:\"
//
__int64 __stdcall gos_GetDriveFreeSpace( char* Path );


//
// Gets the current path
//
void __stdcall gos_GetCurrentPath( char* Buffer,int buf_len );


//
// Create directory. - Returns TRUE for sucess
//
bool __stdcall gos_CreateDirectory( const char* FileName );
//
// Delete directory. - Returns TRUE for sucess  (Directories must be empty)
//
bool __stdcall gos_DeleteDirectory( const char* DirectoryName );

//
// Rename file/directory. - Returns TRUE for sucess
//
bool __stdcall gos_RenameFile( const char* FileNameFrom, const char* FileNameTo );
//
// Delete file. - Returns TRUE for sucess
//
bool __stdcall gos_DeleteFile( const char* FileName );

//
// Find files matching pattern - returns NULL when no more files (Can be used too see if a directory is empty : ie: 0==gos_FindFiles( "\\graphics\\*.*" )
//
char* __stdcall gos_FindFiles( const char* PathFileName );
//
// Continues the previous gos_FindFiles
//
char* __stdcall gos_FindFilesNext();
//
// Stop the previous gos_FindFiles
//
void __stdcall gos_FindFilesClose();

//
// Find directories matching pattern - returns NULL when no more directories
//
char* __stdcall gos_FindDirectories( const char* DirectoryName );
//
// Continues the previous gos_FindDirectoriesNext
//
char* __stdcall gos_FindDirectoriesNext();
//
// Stop the previous gos_FindDirectories
//
void __stdcall gos_FindDirectoriesClose();

//
// Get file size information (-1 if error)
//
DWORD __stdcall gos_FileSize( const char* FileName );
//
// Get current date/time information (only updates one per game logic)
//
__int64 __stdcall gos_GetTimeDate();
//
// Returns an ASCII time/date string from a file time
//
char* __stdcall gos_FileTimeString( __int64 Time );

//
// Set file to read/write
//
void __stdcall gos_FileSetReadWrite( const char* FileName );

//
// sebi: checks if file exists
//
bool __stdcall gos_FileExists( const char* FileName );








//////////////////////////////////////////////////////////////////////////////////
// Ways to specify how to open file.
enum gosEnum_FileWriteStatus 
{
	READONLY,				// Open for READ
	READWRITE,				// Open for READ and WRITE - but clears the file on open
	APPEND					// Open for READ and WRITE - leaves the file alone if it already exists
};

//////////////////////////////////////////////////////////////////////////////////
// Different ways to seek within a file.
enum gosEnum_FileSeekType 
{
	FROMSTART,
	FROMCURRENT,
	FROMEND
};

//////////////////////////////////////////////////////////////////////////////////
// If the file or directory exists, return TRUE
bool __stdcall gos_DoesFileExist( const char* FileName );

//////////////////////////////////////////////////////////////////////////////////
// Open the file found at <path> with the method <writeable> and return a handle
// hfile to it.
void __stdcall gos_OpenFile( HGOSFILE* hfile, const char* path, gosEnum_FileWriteStatus );

//////////////////////////////////////////////////////////////////////////////////
// Close the file specified by handle <hfile>.
void __stdcall gos_CloseFile( HGOSFILE hfile );

//////////////////////////////////////////////////////////////////////////////////
// Read <size> bytes from the file specified by handle <hfile> into the buffer
// pointed to by <buf>.
DWORD __stdcall gos_ReadFile( HGOSFILE hfile, void* buf, DWORD size );

//////////////////////////////////////////////////////////////////////////////////
// Write <size> bytes to the file specified by handle <hfile> from the buffer
// pointed to by <buf>.
DWORD __stdcall gos_WriteFile( HGOSFILE hfile, const void* buf, DWORD size );

