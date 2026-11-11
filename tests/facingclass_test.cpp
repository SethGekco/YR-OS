// VERIFIES 0x4C93D0 (FacingClass::Current), VERIFIES 0x4C9220
// (FacingClass::SetDesired) and VERIFIES 0x4C9480 (FacingClass::IsRotating).
// Expected values come from a Python model of the pseudocode's 16-bit
// arithmetic; the frame counter is a global the test sets.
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

void CheckRaw(char const * what, DirStruct got, unsigned want)
{
	if (got.Raw != want) {
		std::printf("FAIL %s: got %04x want %04x\n", what, got.Raw, want);
		++failures;
	}
}

} // namespace

int main()
{
	FacingClass facing;
	facing.ROT.Raw = 0x1000; // a sixteenth of a turn per frame

	Check("still at start", !facing.IsRotating());
	CheckRaw("initial facing", facing.Current(), 0);

	Unsorted::CurrentFrame = 100;
	Check("set desired starts a turn", facing.SetDesired(DirStruct{0x8000, 0}));
	Check("same desired again is a no-op", !facing.SetDesired(DirStruct{0x8000, 7}));
	Check("timer started now", facing.RotationTimer.StartTime == 100);
	Check("eight frames for half a turn", facing.RotationTimer.TimeLeft == 8);
	Check("rotating", facing.IsRotating());
	CheckRaw("start of the turn", facing.Current(), 0x0000);

	// The 16-bit difference of exactly half a turn is negative, so the
	// facing goes the "down" way round: 0, F000, E000, ... 8000.
	Unsorted::CurrentFrame = 101;
	CheckRaw("after one frame", facing.Current(), 0xF000);
	Unsorted::CurrentFrame = 104;
	CheckRaw("after four frames", facing.Current(), 0xC000);
	Unsorted::CurrentFrame = 107;
	CheckRaw("after seven frames", facing.Current(), 0x9000);
	Check("still rotating at seven", facing.IsRotating());
	Unsorted::CurrentFrame = 108;
	CheckRaw("arrived", facing.Current(), 0x8000);
	Check("done at eight", !facing.IsRotating());
	Unsorted::CurrentFrame = 120;
	CheckRaw("stays arrived", facing.Current(), 0x8000);

	// A new target mid-turn starts from the current interpolated facing.
	Unsorted::CurrentFrame = 100;
	FacingClass turning;
	turning.ROT.Raw = 0x1000;
	turning.DesiredFacing.Raw = 0xC000;
	turning.StartFacing.Raw = 0xC000;
	turning.SetDesired(DirStruct{0x4000, 0});
	CheckRaw("start recorded", turning.StartFacing, 0xC000);
	Unsorted::CurrentFrame = 102;
	CheckRaw("two frames in", turning.Current(), 0xA000);
	turning.SetDesired(DirStruct{0x0000, 0});
	CheckRaw("retarget starts from the current facing", turning.StartFacing, 0xA000);
	Check("retarget restarts the timer", turning.RotationTimer.StartTime == 102 && turning.RotationTimer.TimeLeft == 0x6000 / 0x1000);
	Unsorted::CurrentFrame = 107;
	CheckRaw("retarget: five of six frames, wrapping through zero", turning.Current(), 0xF000);

	// A turn shorter than one step is instantaneous.
	FacingClass small;
	small.ROT.Raw = 0x1000;
	small.SetDesired(DirStruct{0x0800, 0});
	Check("short turn: timer holds zero", small.RotationTimer.TimeLeft == 0);
	Check("short turn: not rotating", !small.IsRotating());
	CheckRaw("short turn: at the target at once", small.Current(), 0x0800);

	// No rate of turn: the facing is always the desired one, no timer.
	// (The constructor, 0x4C91C0, stamps the timer with the frame it runs
	// on and leaves nothing on it.)
	FacingClass instant;
	int const born = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = born + 5;
	instant.SetDesired(DirStruct{0x2000, 0});
	Unsorted::CurrentFrame = born;
	Check("no ROT: timer untouched", instant.RotationTimer.StartTime == born && instant.RotationTimer.TimeLeft == 0);
	Check("no ROT: not rotating", !instant.IsRotating());
	CheckRaw("no ROT: at the target", instant.Current(), 0x2000);

	// The padding word rides along with Desired.
	FacingClass padded;
	padded.SetDesired(DirStruct{0x2000, 0xBEEF});
	Check("padding copied", padded.Current().Padding == 0xBEEF);

	// Quirk: a stopped timer with a negative TimeLeft counts as rotating.
	FacingClass odd;
	odd.ROT.Raw = 0x1000;
	odd.RotationTimer.StartTime = -1;
	odd.RotationTimer.TimeLeft = -1;
	Check("negative time left counts as rotating", odd.IsRotating());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
