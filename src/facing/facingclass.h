#pragma once

#include "runtime/structures.h"
#include "runtime/timer.h"

// A turret or body facing that turns toward a desired direction at a fixed
// rate (YRpp Facing.h). Current() interpolates between StartFacing and
// DesiredFacing by the frames left on RotationTimer.
class FacingClass
{
public:
	DirStruct DesiredFacing{};  // +0x00
	DirStruct StartFacing{};    // +0x04  where the current turn began
	CDTimerClass RotationTimer; // +0x08  frames left in the turn
	DirStruct ROT{};            // +0x14  rate of turn per frame, read as a signed short

	// The facing right now.
	DirStruct Current() const;

	// Sets a new target; false when it is already the target.
	bool SetDesired(DirStruct const & facing);

	// Whether a turn is in progress.
	bool IsRotating() const;

	// Whether a turn is in progress and goes clockwise (the desired facing
	// is ahead of the start, as a signed 16-bit difference) or
	// counter-clockwise (behind it).
	bool IsRotatingCW() const;
	bool IsRotatingCCW() const;
};
