#include "runtime/timer.h"

#include "game/globals.h"
#include "runtime/systemtimer.h"

// gamemd 0x426620 CDTimerClass::CDTimerClass(noinit_t)
void CDTimerClass::ConstructNoInit()
{
}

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

// gamemd 0x4F1B20 CDTimerClass::GetSystemTimeLeft() const (?)
int CDTimerClass::GetSystemTimeLeft() const
{
	int const left = TimeLeft; // +0x08
	if (StartTime == -1) { // +0x00
		return left;
	}
	int const passed = static_cast<int>(SystemTimer::GetTime()) - StartTime; // 0x6C8C40 on +0x04
	if (passed < left) {
		return left - passed;
	}
	return 0;
}

// gamemd 0x4A50A0 Delay_Ticks(int) (?)
void Delay_Ticks(int ticks)
{
	int const start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	int left;
	do {
		left = ticks;
		if (start != -1) {
			int const passed = static_cast<int>(SystemTimer::GetTime()) - start;
			if (passed >= ticks) {
				return;
			}
			left = ticks - passed;
		}
	} while (left != 0);
}
