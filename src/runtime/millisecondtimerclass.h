#pragma once

// The executable's millisecond clock. The class name is the one in its own
// (compiled-out) debug text, "MillisecondTimerClass low = %d"; YRpp names
// none of it. One object is known, at 0x884D88: the clock the deferred
// relighting (LightSourceClass::UpdateLightConverts) budgets its work by.
//
// The constructor asks for the performance counter's frequency and keeps
// ticks per millisecond; Milliseconds() then divides the processor's time
// stamp (RDTSC) by it. Quirk kept: the time stamp and the performance
// counter are different clocks (they agreed on the machines of the time,
// where the counter ran on the time stamp); on a machine where they differ
// the "milliseconds" run as much faster or slower. Without a performance
// counter (frequency 0) the clock stays at 1.0 and reads timeGetTime().

class MillisecondTimerClass
{
public:
	// Ticks per millisecond: 1.0 (no counter, so timeGetTime) or the
	// performance counter's frequency x 0.001.
	MillisecondTimerClass();

	// The destructor (0x5B1E20, reached from the atexit handler 0x40D330):
	// timeEndPeriod(1) when the clock is not 1.0. Quirk kept: the
	// constructor asked for the finer timer resolution in the opposite
	// case (no counter), so the two never pair up.
	~MillisecondTimerClass();

	// (?) The time stamp counter read into StampLow and StampHigh
	// (0x5CAFB0; no caller in the executable). Named by behavior.
	static void Stamp();
	static unsigned StampLow;  // 0xABFB00 (?) the low half (EAX)
	static unsigned StampHigh; // 0xABFAFC (?) the high half (EDX), the dword before

	// (?) The time in milliseconds: the time stamp divided by
	// TicksPerMillisecond on a processor of family 5 or later (asked once,
	// through Game::IdentifyProcessor, while ProcessorFamily is -1) when
	// the clock is not exactly 1.0; else timeGetTime(). Named by behavior.
	long double Milliseconds() const;

	// (?) QueryPerformanceFrequency: the low half of the frequency, the
	// high half into `high`; 0 and 0 when there is no counter. A __fastcall
	// free function in the executable. Named by behavior.
	static unsigned PerformanceFrequency(long * high);

	double TicksPerMillisecond = 1.0; // +0x00

	// (?) 0x82C24C: the processor family Game::IdentifyProcessor answered;
	// -1 until asked.
	static int ProcessorFamily;
	// (?) 0xABEED4: the MMX answer of the same call.
	static bool ProcessorHasMMX;

	// (?) 0x884D88: the clock of the deferred relighting, made at startup
	// (initializer 0x40D310).
	static MillisecondTimerClass Lighting;
};

namespace Platform {

// Platform shim, not a conversion: stands in for the Win32
// QueryPerformanceFrequency the executable imports (0x7E11D8). Answers
// whether there is a counter, and its ticks per second in `frequency`.
// On Windows the real call (platform/perfcounter.cpp sets it before any
// static object is made, so the clock at 0x884D88 asks it as the
// executable's does). The host's answer is no counter, so the clocks read
// timeGetTime (true milliseconds) instead of mixing the host's time stamp
// with a frequency of another clock. A test sets its own.
extern bool (*PerformanceFrequency)(unsigned long long * frequency);

} // namespace Platform
