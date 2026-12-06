#pragma once

// Platform shim, not a conversion: the Win32 performance counter the sound
// system's clock reads, QueryPerformanceFrequency (the import at 0x7E11D8)
// and QueryPerformanceCounter (0x7E11D4). Without a handler: on Windows
// the real calls; on the host its steady clock stands in, counting
// nanoseconds (a frequency of 1,000,000,000 a second). A test installs
// handlers to choose the frequency and the counts, or to have no counter
// at all.
// On Windows perfcounter.cpp also points Platform::PerformanceFrequency
// (runtime/millisecondtimerclass.h) at the real QueryPerformanceFrequency
// before the static objects are made.
namespace Platform {

// QueryPerformanceFrequency: counts a second into `*frequency`; false (and
// `*frequency` 0) when there is no counter.
bool Query_Performance_Frequency(long long * frequency);
extern bool (*QueryPerformanceFrequencyHandler)(long long * frequency);

// QueryPerformanceCounter: the counter into `*count`; false when there is
// none.
bool Query_Performance_Counter(long long * count);
extern bool (*QueryPerformanceCounterHandler)(long long * count);

} // namespace Platform
