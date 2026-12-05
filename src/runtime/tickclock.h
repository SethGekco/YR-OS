#pragma once

// (?) The system clock at 60 ticks a second (named by behavior; YRpp has
// no names here): the milliseconds of timeGetTime since a base taken once,
// times 3, divided by 50. The VQA library's clock with option 4 (0x412540,
// a five-byte jump to Ticks) and the sound clock's fallback read it.
namespace TickClock {

// (?) The base: timeGetTime when Start ran (0 before).
extern unsigned Base; // 0x8B3F14

// (?) Takes the base.
void Start();

// (?) The ticks since the base. Quirk kept: when the clock has not passed
// the base (the same millisecond, or a wrap of the 32-bit clock) the
// difference is taken one less, so the same millisecond reads as
// 0xFFFFFFFF * 3 / 50 in 32 bits (85,899,345); the product of the
// difference and 3 wraps at 2^32 too.
unsigned Ticks();
// (?) The milliseconds since the base, with Ticks' quirk (one less when
// the clock has not passed the base). Named by behavior; nothing in the
// executable calls it.
int Milliseconds();

} // namespace TickClock

// (?) A stopwatch of milliseconds: one word, the start (named by behavior;
// the constructor answers `this`).
struct MillisecondStopwatch
{
	// (?) Starts it: timeGetTime.
	MillisecondStopwatch();

	unsigned Start; // +0x00
	// (?) The milliseconds since the start; the same quirk as
	// TickClock::Ticks (one less when the clock has not passed the start).
	int Elapsed() const;
};
