#include "techno/flashdata.h"

// gamemd 0x4CC770 FlashData::Update()
bool FlashData::Update()
{
	if (DurationRemaining == 0) {
		return false;
	}
	// The count is unsigned in the executable, so a negative duration
	// counts down through 0xFFFFFFFF as well.
	--DurationRemaining;
	FlashingNow = (static_cast<unsigned>(DurationRemaining) & 1) != 0;
	return true;
}
