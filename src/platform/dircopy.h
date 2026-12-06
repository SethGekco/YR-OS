#pragma once

// Platform shim, not a conversion (wave 23b, middle range): the KERNEL32
// calls with which the random map's cache (Generate_Random_Map,
// mapseed/rmgdialog.h) keeps its maps. A test installs handlers; without
// them, on Windows the real calls, on the host its file system answers,
// backslashes taken as separators.
//   CreateDirectoryA (0x7E1108): the directory `path` made (the security
//   attributes, always null in the executable, are not passed on);
//   nonzero on success, 0 when it exists already or cannot be made.
//   CopyFileA (0x7E1104): the file `from` copied to `to`; with
//   `failIfExists` set nothing is copied over an existing file. Nonzero
//   on success.
namespace Platform {

int Create_Directory(char const * path);
extern int (*CreateDirectoryHandler)(char const * path);

int Copy_File(char const * from, char const * to, int failIfExists);
extern int (*CopyFileHandler)(char const * from, char const * to, int failIfExists);

} // namespace Platform
