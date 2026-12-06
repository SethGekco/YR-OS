#pragma once

// Platform shim, not a conversion: stands in for the executable's CD
// prompt, CD::ForceAvailable (0x4790E0, vtable 0x7E4C30) and the drive
// search behind it (0x4A8270: GetVolumeInformationA over the CD drives,
// then the "insert CD" dialog 0x479110). The original answers true at once
// for CD -2 and when the game runs without CDs (the byte at 0x89E3A0);
// there is no CD here, so the answer is always that the data is at hand.
namespace Platform {

bool CD_ForceAvailable(int cd);

// What the shim was asked, for the tests: how often, and for which CD last.
extern int CD_Requests;
extern int CD_LastRequested;

// Stands in for GetVolumeInformationA (0x7E121C) asked for the volume
// label alone (`size` bytes; no serial number, file system name), with
// GetLastError (0x7E1200) when it fails. The host has no drive letters:
// the call goes to the handler a test installs; without one every drive
// fails with ERROR_PATH_NOT_FOUND (3).
// Wave 28d: on Windows (_WIN32), without a handler, the real
// GetVolumeInformationA (`root`, the label into `label`, nothing else
// asked) and, on failure, the real GetLastError. CD_ForceAvailable stays
// the stand-in it is everywhere: it stands for converted code
// (CD::ForceAvailable, cddrive/cd.h), not for a Windows call.
bool Volume_Label(char const * root, char * label, unsigned size, unsigned * lastError);
extern bool (*VolumeLabelHandler)(char const * root, char * label, unsigned size, unsigned * lastError);

} // namespace Platform
