// VERIFIES 0x4C94B0 (FacingClass::IsRotatingCW) and VERIFIES 0x4C94F0
// (FacingClass::IsRotatingCCW). Expected values worked out by hand: the
// turn must be in progress and the 16-bit difference desired - start has
// the sign of the direction.
#include "facing/facingclass.h"

#include "game/globals.h"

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
	Unsorted::CurrentFrame = 100;
	FacingClass facing;
	facing.ROT.Raw = 10;
	facing.StartFacing.Raw = 0;
	facing.DesiredFacing.Raw = 0x1000;
	facing.RotationTimer.StartTime = 100;
	facing.RotationTimer.TimeLeft = 50;
	Check("turning clockwise", facing.IsRotatingCW() && !facing.IsRotatingCCW());

	facing.StartFacing.Raw = 0x1000;
	facing.DesiredFacing.Raw = 0;
	Check("turning counter-clockwise", facing.IsRotatingCCW() && !facing.IsRotatingCW());

	// The difference is a signed 16-bit value: 0xF000 - 0 is -0x1000.
	facing.StartFacing.Raw = 0;
	facing.DesiredFacing.Raw = 0xF000;
	Check("wrap-around turns counter-clockwise", facing.IsRotatingCCW());
	facing.DesiredFacing.Raw = 0x7000;
	Check("below half a turn: clockwise", facing.IsRotatingCW());

	Unsorted::CurrentFrame = 150;
	Check("turn over: neither", !facing.IsRotatingCW() && !facing.IsRotatingCCW());
	Unsorted::CurrentFrame = 100;
	facing.ROT.Raw = 0;
	Check("no rate: neither", !facing.IsRotatingCW() && !facing.IsRotatingCCW());
	facing.ROT.Raw = 10;
	facing.DesiredFacing.Raw = 0;
	facing.StartFacing.Raw = 0;
	Check("no difference: neither", !facing.IsRotatingCW() && !facing.IsRotatingCCW());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
