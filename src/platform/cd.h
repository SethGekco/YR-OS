#pragma once

// Platform shim, not a conversion: the volume label the CD check reads
// (CD::ForceAvailable 0x4790E0 and the drive search behind it are
// converted, cddrive/cd.h).
namespace Platform {

// Stands in for GetVolumeInformationA (0x7E121C): the volume label
// (`size` bytes) and, when asked (Read_Volume_Info 0x751DD0), the serial
// number and the file system's name (`fileSystemSize` bytes), with
// GetLastError (0x7E1200) when it fails. With a handler a test installed
// the call goes there (the label alone). Otherwise on Windows (_WIN32)
// the real GetVolumeInformationA (the longest name and the flags asked
// too, as the executable does, and not kept) and the real GetLastError;
// another host has no drive letters, and every drive fails with
// ERROR_PATH_NOT_FOUND (3).
bool Volume_Label(char const * root, char * label, unsigned size, unsigned * lastError,
	unsigned * serial = nullptr, char * fileSystem = nullptr, unsigned fileSystemSize = 0);
extern bool (*VolumeLabelHandler)(char const * root, char * label, unsigned size, unsigned * lastError);

} // namespace Platform
