#pragma once

#include <cstdint>

// Platform shim, not a conversion: the Windows multimedia timer calls the
// VQA sound code makes (audio/vqasound.h): timeBeginPeriod (the import at
// 0x7E1538) and timeEndPeriod (0x7E152C) around its timer, timeSetEvent
// (0x7E1534) for the timer that feeds the sound buffer and timeKillEvent
// (0x7E1528) to stop it. On Windows, without a handler, the real calls
// (the timer is the system's: the callback runs on its timer thread,
// through a __stdcall trampoline). The host starts no timer thread, so a
// test installs handlers that stand for the system (and calls the
// callback itself); without one the host calls answer as below.
namespace Platform {

// TIMERR_NOCANDO: timeBeginPeriod's answer for a period it cannot give.
constexpr unsigned TIMERR_NOCANDO = 0x61;
// TIME_PERIODIC: the timer fires every `delay` milliseconds.
constexpr unsigned TIME_PERIODIC = 0x1;

// timeBeginPeriod / timeEndPeriod: the timer resolution asked for and
// given back. 0 (TIMERR_NOERROR) on the host without a handler: its clock
// needs nothing.
unsigned Time_Begin_Period(unsigned period);
unsigned Time_End_Period(unsigned period);
extern unsigned (*TimeBeginPeriodHandler)(unsigned period);
extern unsigned (*TimeEndPeriodHandler)(unsigned period);

// A timer callback (LPTIMECALLBACK, __stdcall in the executable): the
// timer's id, a message (0), the user word given to Time_Set_Event and two
// unused words.
using TimeCallback = void (*)(unsigned id, unsigned message, std::uintptr_t user, std::uintptr_t word1,
	std::uintptr_t word2);

// timeSetEvent: `callback` with `user` every (TIME_PERIODIC) or once after
// `delay` milliseconds, at `resolution`; the timer's id, 0 when none was
// made. On the host without a handler: 0 (no timer).
unsigned Time_Set_Event(unsigned delay, unsigned resolution, TimeCallback callback, std::uintptr_t user,
	unsigned flags);
extern unsigned (*TimeSetEventHandler)(unsigned delay, unsigned resolution, TimeCallback callback,
	std::uintptr_t user, unsigned flags);

// timeKillEvent: the timer `id` stopped; 0 (TIMERR_NOERROR) when it was.
// On the host without a handler: 0.
unsigned Time_Kill_Event(unsigned id);
extern unsigned (*TimeKillEventHandler)(unsigned id);

} // namespace Platform
