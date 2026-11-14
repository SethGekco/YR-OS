#include "pending/seams_media.h"

#include "runtime/pending.h"

bool Seam::Media_NoCD = false; // 0x89E3A0

// pending 0x4790A0 FUN_004790a0
int Seam::Media_CurrentCDNumber(int timeout)
{
	return Pending::Call<int>(0x4790A0, timeout);
}
