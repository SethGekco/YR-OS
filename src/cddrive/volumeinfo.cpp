// The drive and directory helpers after CD::VolumeCheck (0x751DD0,
// 0x751EA0; wave 26, upper range).
#include "cddrive/volumeinfo.h"

#include "platform/cd.h"
#include "platform/disk.h"
#include "platform/findfile.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "text/stricmp.h"

#include <cstring>
#include <string>

// gamemd 0x751DD0 Read_Volume_Info(char const *, VolumeInfo *) (?)
bool Read_Volume_Info(char const * root, VolumeInfo * info)
{
	*info = VolumeInfo{}; // rep stos, 0x24 words
	info->DriveType = Platform::Get_Drive_Type(root); // GetDriveTypeA, 0x7E125C
	unsigned sectorsPerCluster = 0;
	unsigned bytesPerSector = 0;
	unsigned freeClusters = 0;
	unsigned totalClusters = 0;
	if (!Platform::Disk_Free_Space(root, &sectorsPerCluster, &bytesPerSector, &freeClusters, &totalClusters)) { // 0x7E1254
		// "GetDiskFreeSpace() failed: %s\n" (0x8465EC; the log 0x4068E0 is
		// compiled out).
		return false;
	}
	info->FreeBytes = sectorsPerCluster * bytesPerSector * freeClusters; // +0x88
	if (freeClusters != 0) {
		return false; // quirk kept: a drive with room is not answered
	}
	info->TotalBytes = sectorsPerCluster * bytesPerSector * totalClusters; // +0x8C
	// GetVolumeInformationA (0x7E121C): the label (0x40 bytes), the serial
	// number, the longest name and the flags (not kept), the file system's
	// name (0x40 bytes). Modelling: the host's shim answers the label
	// alone; Serial and FileSystem stay zeroed.
	unsigned lastError = 0;
	if (!Platform::Volume_Label(root, info->Label, 0x40, &lastError)) {
		// "GetVolumeInformation() - failed: %s\n" (0x8465C4; dropped).
		return false;
	}
	return true;
}

// gamemd 0x751EA0 Count_Directory_Tree(char const *, int *, int *, int *) (?)
void Count_Directory_Tree(char const * pattern, int * directories, int * files, int * bytes)
{
	Platform::FindData found;
	void * const search = Platform::Find_First(pattern, &found); // FindFirstFileA, 0x7E1208
	if (search == Platform::Find_Invalid()) {
		return;
	}
	do {
		if ((found.Attributes & 0x10) == 0) { // the low byte tested
			++*files;
			*bytes += static_cast<int>(found.FileSizeLow); // +0x20
		} else if (Game_stricmp(found.FileName, ".") != 0 && Game_stricmp(found.FileName, "..") != 0) { // 0x7C8D20; 0x826598, 0x846610
			++*directories;
			// 260 bytes on the executable's stack; strcpy and two strcat in
			// line, unbounded: a string here, as long as the path gets.
			std::size_t const length = std::strlen(pattern); // a match came, so not empty
			bool fits = true;
			if constexpr (Fixes::Enabled) {
				// FIX CountTreePathBound: a path longer than the 260 bytes
				// the executable builds it in is not walked.
				fits = length + std::strlen(found.FileName) + 2 <= 260;
			}
			if (fits) {
				std::string path(pattern, length - 1); // the last character dropped
				path += found.FileName;
				path += "\\*"; // 0x84660C
				Count_Directory_Tree(path.c_str(), directories, files, bytes);
			}
		}
	} while (Platform::Find_Next(search, &found) != 0); // FindNextFileA, 0x7E120C
	Platform::Find_Close(search); // 0x7E1300
}
