#include "runtime/timer.h"

#include "game/globals.h"

// gamemd 0x426630 CDTimerClass::GetTimeLeft() const
int CDTimerClass::GetTimeLeft() const
{
	int left = TimeLeft; // +0x08
	if (StartTime != -1) { // +0x00
		int const passed = Unsorted::CurrentFrame - StartTime; // 0xA8ED84
		if (passed < left) {
			return left - passed;
		}
		left = 0;
	}
	return left;
}

// gamemd 0x46B640 CDTimerClass::Start(int)
void CDTimerClass::Start(int duration)
{
	StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	TimeLeft = duration;                // +0x08
}
