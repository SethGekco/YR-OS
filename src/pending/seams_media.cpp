#include "pending/seams_media.h"

#include "cddrive/cddrivemanagerclass.h"

bool Seam::Media_NoCD = false; // 0x89E3A0

int Seam::Media_CurrentCDNumber(int timeout)
{
	return CDDriveManagerClass::GetCurrentCDNumber(timeout); // 0x4790A0
}
