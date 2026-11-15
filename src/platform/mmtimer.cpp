#include "platform/mmtimer.h"

namespace Platform {

unsigned (*TimeBeginPeriodHandler)(unsigned period) = nullptr;
unsigned (*TimeEndPeriodHandler)(unsigned period) = nullptr;
unsigned (*TimeSetEventHandler)(unsigned delay, unsigned resolution, TimeCallback callback, std::uintptr_t user,
	unsigned flags) = nullptr;
unsigned (*TimeKillEventHandler)(unsigned id) = nullptr;

unsigned Time_Begin_Period(unsigned period)
{
	return TimeBeginPeriodHandler != nullptr ? TimeBeginPeriodHandler(period) : 0;
}

unsigned Time_End_Period(unsigned period)
{
	return TimeEndPeriodHandler != nullptr ? TimeEndPeriodHandler(period) : 0;
}

unsigned Time_Set_Event(unsigned delay, unsigned resolution, TimeCallback callback, std::uintptr_t user,
	unsigned flags)
{
	return TimeSetEventHandler != nullptr ? TimeSetEventHandler(delay, resolution, callback, user, flags) : 0;
}

unsigned Time_Kill_Event(unsigned id)
{
	return TimeKillEventHandler != nullptr ? TimeKillEventHandler(id) : 0;
}

} // namespace Platform
