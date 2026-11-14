#include "cddrive/cddrivemanagerclass.h"

#include "platform/windowops.h"

#include <cstring>

CDDriveManagerClass CDDriveManagerClass::Instance; // 0xA8E8E8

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
