#include "facing/facingclass.h"

#include "game/globals.h"

#include <cstdlib>

namespace {

// The timer arithmetic the three functions inline: frames left, or 0 once
// the frames since StartTime have used up TimeLeft. A stopped timer
// (StartTime -1) reports TimeLeft as it is, negative values included.
int Frames_Left(CDTimerClass const & timer)
{
	int left = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime;
		if (left <= passed) {
			return 0;
		}
		left -= passed;
	}
	return left;
}

} // namespace

// gamemd 0x4C93D0 FacingClass::Current() const
DirStruct FacingClass::Current() const
{
	if (static_cast<short>(ROT.Raw) <= 0) {
		return DesiredFacing;
	}
	if (Frames_Left(RotationTimer) == 0) {
		return DesiredFacing;
	}

	// All of this is 16-bit arithmetic in the original: the turn's extent,
	// the number of frames it takes at ROT per frame, and the frames left.
	short const difference = static_cast<short>(DesiredFacing.Raw - StartFacing.Raw);
	short const steps = static_cast<short>(std::abs(static_cast<int>(difference)) / static_cast<short>(ROT.Raw));
	DirStruct result = DesiredFacing; // keeps the padding word
	if (steps < 1) {
		return result;
	}
	short const left = static_cast<short>(Frames_Left(RotationTimer));
	result.Raw = static_cast<unsigned short>(
		static_cast<short>(DesiredFacing.Raw) - static_cast<short>(difference / steps) * left);
	return result;
}

// gamemd 0x4C9220 FacingClass::SetDesired(DirStruct const &)
bool FacingClass::SetDesired(DirStruct const & facing)
{
	// Only the value is compared; the padding word is ignored.
	if (DesiredFacing.Raw == facing.Raw) {
		return false;
	}
	short const rate = static_cast<short>(ROT.Raw);
	StartFacing = Current(); // inlined in the original
	DesiredFacing = facing;
	if (rate > 0) {
		short const difference = static_cast<short>(facing.Raw - StartFacing.Raw);
		RotationTimer.StartTime = Unsorted::CurrentFrame;
		// Quirk: the original also stores an uninitialised stack word into
		// the timer's clock field (+0x0C). Nothing reads it; it is left
		// alone here.
		RotationTimer.TimeLeft = std::abs(static_cast<int>(difference)) / rate;
	}
	return true;
}

// gamemd 0x4C9480 FacingClass::IsRotating() const
bool FacingClass::IsRotating() const
{
	if (static_cast<short>(ROT.Raw) > 0) {
		// A stopped timer with a negative TimeLeft counts as rotating here
		// (the test is "not zero", not "positive").
		if (Frames_Left(RotationTimer) != 0) {
			return true;
		}
	}
	return false;
}

// gamemd 0x4C94B0 FacingClass::IsRotatingCW() const
bool FacingClass::IsRotatingCW() const
{
	// IsRotating inlined, then the sign of the 16-bit difference.
	if (!IsRotating()) {
		return false;
	}
	return static_cast<short>(DesiredFacing.Raw - StartFacing.Raw) > 0;
}

// gamemd 0x4C94F0 FacingClass::IsRotatingCCW() const
bool FacingClass::IsRotatingCCW() const
{
	if (!IsRotating()) {
		return false;
	}
	return static_cast<short>(DesiredFacing.Raw - StartFacing.Raw) < 0;
}
