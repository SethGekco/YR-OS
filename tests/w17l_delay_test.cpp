// The busy wait on the system timer and a countdown's time left on it
// (wave 17b, lower range). Expected values by hand from the disassembly:
// the wait ends once the 16 ms ticks passed reach the count, at once for
// 0 or fewer; the time left is the count less the ticks passed, 0 after.
// VERIFIES 0x4A50A0
// VERIFIES 0x4F1B20
#include "platform/time.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	unsigned const before = SystemTimer::GetTime();
	Delay_Ticks(3);
	unsigned const after = SystemTimer::GetTime();
	Check("three ticks: at least three ticks passed", after - before >= 3);
	Check("three ticks: not many more", after - before < 600);

	unsigned const start = Platform_TimeGetTime();
	Delay_Ticks(0);
	Delay_Ticks(-5);
	Check("zero or fewer: at once", Platform_TimeGetTime() - start < 16);

	// The time left on the system clock.
	CDTimerClass timer;
	timer.StartTime = -1;
	timer.TimeLeft = 40;
	Check("time left: never started, TimeLeft as it is", timer.GetSystemTimeLeft() == 40);
	timer.TimeLeft = -7;
	Check("time left: never started, negative too", timer.GetSystemTimeLeft() == -7);
	timer.TimeLeft = 1000;
	timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	int const left = timer.GetSystemTimeLeft();
	Check("time left: just started, at most the count", left <= 1000 && left > 990);
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 400;
	int const later = timer.GetSystemTimeLeft();
	Check("time left: 400 ticks ago, about 600", later <= 600 && later > 590);
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 1000;
	Check("time left: used up, 0", timer.GetSystemTimeLeft() == 0);
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 5000;
	Check("time left: long used up, 0", timer.GetSystemTimeLeft() == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
