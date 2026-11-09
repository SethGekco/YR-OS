// VERIFIES 0x55AF60 (Detail::GetMinFrameRate), VERIFIES 0x55AF40
// (Detail::SetMinFrameRate) and VERIFIES 0x55AF50 (Detail::SetBufferZoneWidth).
// Expected values by hand from the pseudocode.
#include "game/fpscounter.h"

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
	Detail::SetMinFrameRate(20);
	Detail::SetBufferZoneWidth(5);
	Check("setters", Detail::MinFrameRate == 20 && Detail::BufferZoneWidth == 5);

	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 30;
	Check("full detail, fast enough: the minimum", Detail::GetMinFrameRate() == 20 && !FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 20;
	Check("exactly the minimum is fast enough", Detail::GetMinFrameRate() == 20 && !FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 19;
	Check("too slow: effects reduced, the buffered threshold", Detail::GetMinFrameRate() == 25 && FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 24;
	Check("reduced, under the buffered threshold", Detail::GetMinFrameRate() == 25 && FPSCounter::ReducedEffects);
	FPSCounter::CurrentFrameRate = 25;
	Check("reduced, back at the buffered threshold: effects return", Detail::GetMinFrameRate() == 20 && !FPSCounter::ReducedEffects);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
