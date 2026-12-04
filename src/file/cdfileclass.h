#pragma once

#include "file/bufferiofileclass.h"

// A buffered file that is also looked for along the search paths (the
// CD drives) when it is not found as named (YRpp CCFileClass.h, class
// CDFileClass; the vtable at 0x7E1668), 0x58 bytes.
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

	// (?) Every list SetSearchPaths was handed, each after a ';' (0x89E41C;
	// 0x204 bytes to the next global, taken as 0x200). Named by behavior.
	static char RawPath[0x200];

	// (?) Adds the drives of a ';'-separated `list` (in ECX) to the search
	// list. Null: false. The list is first appended to RawPath (after a
	// ';'; quirk kept: the test that should skip this when `list` is
	// RawPath compares the copy, so it never does); then each entry that
	// is not empty, given a trailing '\' unless it ends in ':' or '\':
	// "?:..." stands for the drive in use (CurrentDrive, when there is
	// one: the entry counts as found, and is added with the drive's letter
	// for '?' when CDDriveManagerClass::GetCDNumber(drive, 0x78) answers 0
	// or more); any other entry names its drive by its first byte (counted
	// from 'A', signed; A: and before are skipped) and is added, and
	// counts as found, when GetCDNumber answers 2 (the game's disc). True
	// when no entry was found. The strcat into RawPath and the strcpy of
	// an entry are unbounded (FIX CDSearchPathBound in the body cuts them
	// to their buffers). Named by behavior.
	static bool SetSearchPaths(char const * list);

	// (?) Whether drive `disk` (0 for A:; in ECX) holds anything: the
	// pattern "?:\\*.*" (0x81C8F0) with the drive's letter for '?' (the
	// low byte plus 'A') matches some file or directory (FindFirstFileA,
	// the search closed at once). Nothing in the executable calls it.
	// Named by behavior.
	static bool Is_Disk_Inserted(int disk);

	// (?) ClearSearchPaths, then SetSearchPaths(RawPath) (a jump), which
	// appends RawPath to itself (the quirk above). Named by behavior.
	static bool RefreshSearchPaths();

	// (?) The search of FindFirst and FindNext (0x81C8EC; INVALID_HANDLE_
	// VALUE while there is none). Named by behavior.
	static void * FindHandle;

	// (?) Looks for `name` (in ECX; a pattern, FindFirstFileA's) as named,
	// then after each search path in turn; the first match that is not a
	// directory, hidden, system or temporary file (attributes 0x116) puts
	// its file name into `name` and its search into FindHandle: true. A
	// search left open before is closed first. A null `name`: false,
	// nothing done. Quirk kept: a search whose first match is refused is
	// not closed. A path and name longer than the 260-byte buffer run past
	// it (FIX CDFindPatternBound in the body cuts them). Named by behavior.
	static bool FindFirst(char * name);

	// (?) The next match of FindHandle's search into `name` (in ECX):
	// true; without a search or another match `name` is made empty: false.
	// The attributes are not looked at. A null `name`: false. Named by
	// behavior.
	static bool FindNext(char * name);

	// (?) FindHandle's search closed (FindClose) and forgotten; nothing
	// without one. Named by behavior.
	static void FindClose();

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
