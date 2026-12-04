#include "runtime/systemtimer.h"

#include "platform/time.h"

// gamemd 0x6C8C40 SystemTimer::GetTime()
// gamemd 0x6C8C50 SystemTimer::GetTime()
// (0x6C8C50 is a second copy of the same bytes.)
unsigned SystemTimer::GetTime()
{
	// timeGetTime() >> 4: the clock is read in 16-millisecond steps.
	return Platform_TimeGetTime() >> 4;
}
