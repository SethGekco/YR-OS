#include "runtime/tickclock.h"

#include "platform/time.h"

namespace TickClock {

unsigned Base = 0; // 0x8B3F14 (.bss)

// gamemd 0x4E2440 TickClock::Start() (?)
void Start()
{
	Base = Platform_TimeGetTime(); // timeGetTime (0x7E1530)
}

// gamemd 0x4E24A0 TickClock::Ticks() (?)
unsigned Ticks()
{
	unsigned const now = Platform_TimeGetTime(); // timeGetTime (0x7E1530)
	if (now <= Base) {
		return (now - Base - 1u) * 3u / 50u; // 32-bit, the quirk of the header
	}
	return (now - Base) * 3u / 50u;
}

} // namespace TickClock

// gamemd 0x4E2450 MillisecondStopwatch::MillisecondStopwatch() (?)
MillisecondStopwatch::MillisecondStopwatch()
	: Start(Platform_TimeGetTime()) // +0x00
{
}

// gamemd 0x4E2460 MillisecondStopwatch::Elapsed() const (?)
int MillisecondStopwatch::Elapsed() const
{
	unsigned const now = Platform_TimeGetTime();
	if (now <= Start) {
		return static_cast<int>(now - Start - 1u); // the quirk: -1 for the same millisecond
	}
	return static_cast<int>(now - Start);
}

// gamemd 0x4E2480 TickClock::Milliseconds() (?)
int TickClock::Milliseconds()
{
	unsigned const now = Platform_TimeGetTime(); // timeGetTime (0x7E1530)
	if (now <= Base) { // 0x8B3F14
		return static_cast<int>(now - Base - 1u);
	}
	return static_cast<int>(now - Base);
}
