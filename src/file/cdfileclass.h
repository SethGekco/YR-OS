#pragma once

#include "file/bufferiofileclass.h"

// A buffered file that is also looked for along the search paths (the
// CD drives) when it is not found as named (YRpp CCFileClass.h, class
// CDFileClass; the vtable at 0x7E1668), 0x58 bytes. Not converted: the
// search-path setup from a ';'-separated list (0x47AB10, with 0x47AAC0 in
// front of it), which asks the CD drives for their volume names.
class Wstring;

class CDFileClass : public BufferIOFileClass
{
public:
	// (?) One search path: a singly linked list the executable keeps at
	// 0x89E410 (the first node). Named by behavior; YRpp does not declare
	// it.
	struct SearchPath
	{
		SearchPath * Next;  // +0x00
		char const * Path;  // +0x04  with its trailing separator
	};
	static SearchPath * First; // 0x89E410

	// (?) The CD drive in use and the one before it, as drive numbers (0 is
	// A:). YRpp reads 0x89E414 as a CDDriveManagerClass pointer; the
	// executable adds 'A' to it (0x47AB10) and compares it with drive
	// numbers (0x4A8270). Named by behavior.
	static int CurrentDrive; // 0x89E414
	static int LastDrive;    // 0x89E418

	// (?) Remembers `drive` as the drive in use and the previous one as the
	// last. Named by behavior.
	static void SetDrive(int drive);

	// (?) Appends a copy of `path` to the search list. Named by behavior.
	static void AddSearchPath(char const * path);

	// (?) Frees the search list: each path, then its node. Named by
	// behavior.
	static void ClearSearchPaths();

	// A BufferIOFileClass with the search enabled.
	CDFileClass();

	// (?) The same, then CDFileClass's SetFileName, called directly.
	explicit CDFileClass(char const * fileName);
	explicit CDFileClass(Wstring const & fileName);

	// Nothing of its own: the vtable is set back to this class's and
	// BufferIOFileClass's destructor follows (a jump).
	~CDFileClass() override;

	// Sets the name; when the search is enabled, there are search paths
	// and the file does not exist as named, each path plus the name is
	// tried in turn and the first that exists kept, else the plain name
	// again. Answers the name. The original builds each candidate in a
	// 260-byte local without a bound; here a longer candidate is cut.
	char const * SetFileName(char const * fileName) override;

	// BufferIOFileClass's Open, nothing more.
	bool Open(FileAccessMode access) override;

	// Closes (BufferIOFileClass's Close, called directly), reports a null
	// name through CDCheck, sets the name (with the search unless it is off
	// or the file is opened for writing only) and opens.
	bool OpenEx(char const * fileName, FileAccessMode access) override;

	bool IsDisabled = false; // +0x54  the search is off
};
