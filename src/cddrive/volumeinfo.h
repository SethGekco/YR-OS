#pragma once

// (?) What 0x751DD0 tells of a drive: the block CD::VolumeCheck has in
// line (0x90 bytes, cleared first). Named by behavior.
struct VolumeInfo
{
	unsigned DriveType = 0;     // +0x00  GetDriveTypeA
	char Label[0x40] = {};      // +0x04  the volume label
	unsigned Serial = 0;        // +0x44  the volume serial number
	char FileSystem[0x40] = {}; // +0x48  the file system's name
	unsigned FreeBytes = 0;     // +0x88  sectors a cluster * bytes a sector * free clusters
	unsigned TotalBytes = 0;    // +0x8C  the same with the total clusters
};

// (?) `*info` cleared, then filled for the drive whose root `root` names
// (0x751DD0, a __fastcall: `root` ECX, `info` EDX): the drive type, the
// free bytes (32-bit products), and only when no cluster is free (a
// pressed disc) the total bytes and the volume information. False when
// GetDiskFreeSpaceA or GetVolumeInformationA fails (each logged, the log
// dropped) or a cluster is free; true otherwise. No caller. Named by
// behavior.
bool Read_Volume_Info(char const * root, VolumeInfo * info);

// (?) The files, their bytes and the directories under the search pattern
// `pattern` (a path ending in one character the walk replaces, as "*"),
// counted into `*files`, `*bytes` (the low words of the sizes) and
// `*directories` (0x751EA0, a __fastcall: `pattern` ECX, `directories`
// EDX, the rest on the stack): each match (FindFirstFileA/FindNextFileA)
// that is a directory other than "." and ".." (_stricmp) counts and is
// walked as `pattern` less its last character + its name + "\*"; any other
// match counts as a file. The search handle is closed after. The path is
// built in 260 bytes, unbounded (see FIX CountTreePathBound). No caller.
// Named by behavior.
void Count_Directory_Tree(char const * pattern, int * directories, int * files, int * bytes);
