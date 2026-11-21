#pragma once

// Platform shim, not a conversion: Windows' FindFirstFileA (the import at
// 0x7E1208), FindNextFileA (0x7E120C) and FindClose (0x7E1300), which the
// sound system's index (AudioIDXData::Create) calls to ask whether its
// path is a directory. Of WIN32_FIND_DATAA only the attributes and the
// name are declared (the executable reads only the attributes). A test
// installs handlers; without them the pattern is taken as a literal path
// of the host (no wildcards; backslashes count as separators): one match
// when it exists, a directory's attributes FILE_ATTRIBUTE_DIRECTORY, a
// file's FILE_ATTRIBUTE_NORMAL.
namespace Platform {

constexpr unsigned FILE_ATTRIBUTE_DIRECTORY = 0x10;
constexpr unsigned FILE_ATTRIBUTE_NORMAL = 0x80;

// WIN32_FIND_DATAA (0x140 bytes in the executable).
struct FindData
{
	unsigned Attributes = 0;  // +0x00  dwFileAttributes
	char FileName[260] = {};  // +0x2C  cFileName
	// The 8.3 name, empty when the long name is one already (and always
	// from the host default: the host has no short names).
	char AlternateFileName[14] = {}; // +0x130  cAlternateFileName
};

// INVALID_HANDLE_VALUE, what Find_First answers when nothing matches.
void * Find_Invalid();

// FindFirstFileA: the first match of `pattern` into `*data`, and a handle
// for Find_Next; Find_Invalid() when there is none.
void * Find_First(char const * pattern, FindData * data);
extern void * (*FindFirstHandler)(char const * pattern, FindData * data);

// FindNextFileA: the next match into `*data`; 0 when there is none.
int Find_Next(void * handle, FindData * data);
extern int (*FindNextHandler)(void * handle, FindData * data);

// FindClose: nonzero when the handle was given back.
int Find_Close(void * handle);
extern int (*FindCloseHandler)(void * handle);

} // namespace Platform
