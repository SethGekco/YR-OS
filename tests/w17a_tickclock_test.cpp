// The system clock at 60 ticks a second and the millisecond stopwatch
// (runtime/tickclock.h) and the two six-byte functions of the sound code
// the VQA library calls (audio/vqasound.h), wave 17a, foundation pass. The
// clock is the host's (platform/time.h, no stand-in): the checks allow a
// few milliseconds to pass, and the same-millisecond quirk is tried until
// the clock does not move between the base and the read. Expected values
// by hand: 1,000 ms are 60 ticks; the same millisecond reads as
// 0xFFFFFFFF * 3 mod 2^32 / 50 = 0xFFFFFFFD / 50 = 85,899,345.
//
// VERIFIES 0x4E2440
// VERIFIES 0x4E24A0
// VERIFIES 0x4E2450
// VERIFIES 0x4E2460
// VERIFIES 0x4125F0
// VERIFIES 0x412600
#include "audio/vqasound.h"
#include "platform/time.h"
#include "runtime/tickclock.h"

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

void TestTickClock()
{
	unsigned const before = Platform_TimeGetTime();
	TickClock::Start();
	unsigned const after = Platform_TimeGetTime();
	Check("start: the base is now", TickClock::Base - before <= after - before);

	TickClock::Base = Platform_TimeGetTime() - 1000u;
	unsigned const ticks = TickClock::Ticks();
	Check("ticks: 1,000 ms are 60", ticks >= 60 && ticks < 63);

	TickClock::Base = Platform_TimeGetTime() - 50u;
	Check("ticks: 50 ms are 3", TickClock::Ticks() == 3 || TickClock::Ticks() == 4);

	// The quirk: the same millisecond is one less than nothing.
	bool same = false;
	bool other = false;
	for (int i = 0; i < 1000 && !same; ++i) {
		TickClock::Base = Platform_TimeGetTime();
		unsigned const read = TickClock::Ticks();
		same = read == 85899345u;
		other = other || (read != 85899345u && read > 1);
	}
	Check("ticks: the same millisecond", same && !other);

	// A base ahead of the clock (a wrap): the difference wraps, minus one,
	// times 3 wraps. 5,000 ms ahead: (2^32 - 5001) * 3 mod 2^32 / 50.
	TickClock::Base = Platform_TimeGetTime() + 5000u;
	unsigned const ahead = TickClock::Ticks();
	Check("ticks: a base ahead", ahead >= 85899045u && ahead <= 85899050u);
	TickClock::Base = 0;
}

void TestStopwatch()
{
	unsigned const before = Platform_TimeGetTime();
	MillisecondStopwatch watch;
	unsigned const after = Platform_TimeGetTime();
	Check("stopwatch: started now", watch.Start - before <= after - before);

	watch.Start = Platform_TimeGetTime() - 250u;
	int const elapsed = watch.Elapsed();
	Check("stopwatch: 250 ms", elapsed >= 250 && elapsed < 300);

	bool same = false;
	bool other = false;
	for (int i = 0; i < 1000 && !same; ++i) {
		MillisecondStopwatch fresh;
		int const read = fresh.Elapsed();
		same = read == -1;
		other = other || read < -1 || read > 1;
	}
	Check("stopwatch: the same millisecond is -1", same && !other);

	watch.Start = Platform_TimeGetTime() + 100u;
	int const ahead = watch.Elapsed();
	Check("stopwatch: a start ahead", ahead <= -100 && ahead > -110);
}

void TestVqaSound()
{
	Check("0x4125F0: 1", Audio_Unknown4125F0() == 1);
	Check("0x412600: 1", Audio_Unknown412600() == 1);
}

} // namespace

int main()
{
	TestTickClock();
	TestStopwatch();
	TestVqaSound();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_tickclock: all passed\n");
	return 0;
}
