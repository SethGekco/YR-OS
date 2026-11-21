#pragma once

// Platform shim, not a conversion: the kernel32 calls the free disk space
// check (Game::Free_Disk_Space, 0x48DD50) and the CD volume check
// (CD::VolumeCheck, 0x751C30) make (wave 21b, lower range). The host has
// no drive letters: each call goes to the handler a test installs; without
// one it answers as noted.
namespace Platform {

// GetLogicalDriveStringsA (0x7E1154): the roots of the drives ("a:\\",
// "c:\\", ...) one after the other, each with its terminator, and an empty
// one last, written into `buffer` (`size` bytes); the length written
// without the last terminator, 0 when it fails. 0 without a handler (no
// drives).
unsigned Logical_Drive_Strings(unsigned size, char * buffer);
extern unsigned (*LogicalDriveStringsHandler)(unsigned size, char * buffer);

// GetDiskFreeSpaceA (0x7E1254) for the drive whose root `root` names (null:
// the current directory's): its cluster size in sectors and bytes per
// sector, its free and its total clusters. False without a handler.
bool Disk_Free_Space(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters);
extern bool (*DiskFreeSpaceHandler)(char const * root, unsigned * sectorsPerCluster, unsigned * bytesPerSector,
	unsigned * freeClusters, unsigned * totalClusters);

// GetDiskFreeSpaceExA, which the game looks up by name (GetModuleHandleA
// "KERNEL32.DLL" (0x7E1240), then GetProcAddress (0x7E1250)): whether the
// look-up finds it. True; a test clears it for a kernel32 without it (the
// first Windows 95).
extern bool DiskFreeSpaceExFound;

// GetDiskFreeSpaceExA for the drive whose root `root` names (null: the
// current directory's): the bytes free to the caller, the drive's size and
// its free bytes. The handler's answer when there is one; without one the
// host's file system answers for the working directory (std::filesystem::
// space), false when it cannot.
bool Disk_Free_Space_Ex(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree);
extern bool (*DiskFreeSpaceExHandler)(char const * root, unsigned long long * available, unsigned long long * total,
	unsigned long long * totalFree);

} // namespace Platform
