#pragma once

// Platform shim, not a conversion (wave 23b, middle range): the KERNEL32
// calls with which View_Html_External (ui/viewhtml.h) makes a temporary
// file. A test installs handlers; without them, on Windows the real calls
// (as below with Windows' own directory and names "<prefix><hex>.TMP");
// on the host its temporary directory stands in for Windows' own.
//   GetWindowsDirectoryA (0x7E10E8): the directory into `buffer` (`size`
//   bytes); its length, 0 on failure. Without a handler the host's
//   temporary directory (TMPDIR, else /tmp).
//   GetTempFileNameA (0x7E10E4) with a `unique` number of 0: a file
//   "<directory>/<prefix><hex>.tmp" made empty (a name not taken yet) and
//   its name into `buffer` (260 bytes); the number used, 0 on failure.
//   Without a handler the number counts up from the process id until the
//   name is free.
namespace Platform {

unsigned Windows_Directory(char * buffer, unsigned size);
extern unsigned (*WindowsDirectoryHandler)(char * buffer, unsigned size);

unsigned Temp_File_Name(char const * directory, char const * prefix, unsigned unique, char * buffer);
extern unsigned (*TempFileNameHandler)(char const * directory, char const * prefix, unsigned unique, char * buffer);

} // namespace Platform
