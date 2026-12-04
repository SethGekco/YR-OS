#include "cddrive/cddrivemanagerclass.h"

#include "file/cdfileclass.h"
#include "game/globals.h"
#include "pending/seams_media.h"
#include "platform/cd.h"
#include "platform/file.h"
#include "platform/windowops.h"
#include "runtime/systemtimer.h"
#include "text/stricmp.h"

#include <cstdio>

#include <cstring>

// gamemd 0x4E80F0 CDDriveManagerClass::Instance initializer (?)
// gamemd 0x4E8110 CDDriveManagerClass::Instance exit routine (?)
CDDriveManagerClass CDDriveManagerClass::Instance; // 0xA8E8E8; the exit routine 0x4E8110 jumps to the destructor 0x4E6140

// gamemd 0x4E6140 CDDriveManagerClass::~CDDriveManagerClass() (?)
CDDriveManagerClass::~CDDriveManagerClass()
{
}

// gamemd 0x4E6070 CDDriveManagerClass::CDDriveManagerClass()
CDDriveManagerClass::CDDriveManagerClass()
{
	Count = 0;      // +0x68
	unknown_6C = 0; // +0x6C
	// "GetCDClass constructor\n" (0x4068E0, a no-op print).
	// Quirk kept: 26 bytes, not 26 entries (six dwords and a word of -1).
	unsigned char * const bytes = reinterpret_cast<unsigned char *>(&Drives[0]);
	std::memset(bytes, 0xFF, 26);
	char root[4];
	std::memcpy(root, "a:\\", 4); // 0x822C50
	for (char letter = 'c'; letter < '{'; ++letter) {
		root[0] = letter;
		if (Platform::Get_Drive_Type(root) == 5) { // GetDriveTypeA, DRIVE_CDROM
			Drives[Count] = letter - 'a';
			++Count;
			// "CD drive found - %c:\n" with the upper-case letter (dropped).
		}
	}
	if (Count == 0) {
		for (char letter = 'a'; letter < 'c'; ++letter) {
			root[0] = letter;
			if (Platform::Get_Drive_Type(root) == 5) {
				Drives[Count] = letter - 'a';
				++Count;
			}
		}
		// "No CD drives found\n" when there is still none (dropped).
	}
}

// gamemd 0x4A80D0 CDDriveManagerClass::GetCDNumber(int, int)
int CDDriveManagerClass::GetCDNumber(int drive, int timeout)
{
	// The clock is read twice; the first reading is overwritten unused.
	unsigned const start = SystemTimer::GetTime(); // 0x6C8C40
	char const letter = static_cast<char>('A' + drive);
	char root[0x80];
	char label[0x80];
	std::snprintf(root, sizeof root, "%c:\\", letter); // 0x81C4B4, wsprintfA
	unsigned lastError = 0;
	while (!Platform::Volume_Label(root, label, 0x7F, &lastError)) { // GetVolumeInformationA, 0x7E121C
		int left = timeout;
		if (start != 0xFFFFFFFFu) {
			int const elapsed = static_cast<int>(SystemTimer::GetTime() - start);
			if (elapsed >= timeout) {
				return -1;
			}
			left = timeout - elapsed;
		}
		if (left == 0) {
			return -1;
		}
		if (lastError != 0x15) { // GetLastError: ERROR_NOT_READY
			return -1;
		}
		std::snprintf(root, sizeof root, "%c:\\", letter);
	}
	if (Game_stricmp("YR1", label) != 0) { // 0x81FFC0; 0x7C8D20
		return -1;
	}
	for (int tries = 0; tries < 2; ++tries) {
		char path[0x80];
		std::snprintf(path, sizeof path, "%c:\\YR1.dsk", letter); // 0x81FFB4
		// CreateFileA(GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, normal).
		int const handle = Platform::File_Open(path, Platform::FileOpenMode::Probe); // 0x7E11BC
		if (handle != Platform::InvalidFileHandle) {
			Platform::File_Close(handle); // 0x7E11E0
			return 2;
		}
	}
	return -1;
}

// gamemd 0x4790A0 CDDriveManagerClass::GetCurrentCDNumber(int) (?)
int CDDriveManagerClass::GetCurrentCDNumber(int timeout)
{
	return GetCDNumber(CDFileClass::CurrentDrive, timeout); // 0x89E414; jmp 0x4A80D0
}

// gamemd 0x4790B0 CDDriveManagerClass::SetRequiredCD(int) (?)
void CDDriveManagerClass::SetRequiredCD(int cd)
{
	if (Seam::Media_NoCD) { // 0x89E3A0, compared with 1
		Game::RequiredCD = -2; // 0x81C1D0
		return;
	}
	// Any disc number is Yuri's Revenge's (quirk kept).
	Game::RequiredCD = cd < 0 ? cd : 2;
}
