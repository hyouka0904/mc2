//===========================================================================//
// Copyright (C) Microsoft Corporation. All rights reserved.                 //
//===========================================================================//

#pragma once

#include"stuff.hpp"

namespace Stuff {

	//////////////////////////////////////////////////////////////////////////////////
	//////////////////////////////////////////////////////////////////////////////////
	// ****************************	   DATABASE API	   **************************** //
	//////////////////////////////////////////////////////////////////////////////////
	//////////////////////////////////////////////////////////////////////////////////

	class Record;
	class RecordHandle;
	class Database;
	class DatabaseHandle;

	class RecordHandle
	{
	public:
		DatabaseHandle
			*m_databaseHandle;
		DWORD
			m_ID;
		const char*
			m_name;
		__int64
			m_timeStamp;
		DWORD
			m_length;
		const void*
			m_data;
		const Record*
			m_record;

		//
		// FindName - Returns a pointer to the Data contained in the record with the Name specified, also fills in a pointer to the record ID number.
		//       True is returned if a record is found
		//       The info fields will be changed to point at the database's copy of the field
		//
		bool
			FindName();

		void
			TestInstance() const;
	};

	class DatabaseHandle
	{
		friend class Database;
		friend class Record;
		friend class RecordHandle;

	public:
		Database
			*m_dataBase;

		DatabaseHandle(
			const char* filename,
			bool read_only
		);
		~DatabaseHandle();

		void
			Save();


		void
			TestInstance() const;

	protected:
		void*
			m_handle;
		bool
			m_dirtyFlag,
			m_readOnly;
		size_t
			m_currentRecord,
			m_baseAddress;
		Record
			*m_currentPointer;
		MString
			m_fileName;
	};

}
