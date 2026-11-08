// VERIFIES 0x4CC770 (FlashData::Update). Expected values worked out by hand:
// the count goes down by one per call and the flag follows its parity.
#include "techno/flashdata.h"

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
	FlashData flash;
	flash.DurationRemaining = 3;
	Check("3 -> 2, even: off", flash.Update() && flash.DurationRemaining == 2 && !flash.FlashingNow);
	Check("2 -> 1, odd: on", flash.Update() && flash.DurationRemaining == 1 && flash.FlashingNow);
	Check("1 -> 0, even: off", flash.Update() && flash.DurationRemaining == 0 && !flash.FlashingNow);
	flash.FlashingNow = true;
	Check("0: nothing happens", !flash.Update() && flash.DurationRemaining == 0 && flash.FlashingNow);

	flash.DurationRemaining = -1;
	Check("quirk: a negative count keeps counting", flash.Update() && flash.DurationRemaining == -2 && !flash.FlashingNow);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
