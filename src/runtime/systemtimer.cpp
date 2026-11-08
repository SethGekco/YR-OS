#include "runtime/systemtimer.h"

#include "platform/time.h"

// gamemd 0x6C8C40 SystemTimer::GetTime()
unsigned SystemTimer::GetTime()
{
	// timeGetTime() >> 4: the clock is read in 16-millisecond steps.
	return Platform_TimeGetTime() >> 4;
}
