#pragma once

#include "runtime/structures.h"
#include "runtime/timer.h"

// A turret or body facing that turns toward a desired direction at a fixed
// rate (YRpp Facing.h). Current() interpolates between StartFacing and
// DesiredFacing by the frames left on RotationTimer.
class FacingClass
{
public:
	// A facing looking north that does not turn: both facings and the
	// rate zero, the timer stamped with the current frame with nothing
	// left on it (its clock slot, +0x0C, is not written).
	FacingClass();

	// A facing looking north that turns `rateOfTurn` steps of 256 a
	// frame: 127 at most; the low byte of the rate becomes the high byte
	// of ROT (a negative rate so gives a negative ROT). The timer is
	// stamped with the current frame, nothing left on it.
	explicit FacingClass(int rateOfTurn);

	// (?) The direction asked for, as it stands (no turning is worked
	// out): DesiredFacing copied into `result`, which is answered. Named
	// by behavior.
	DirStruct * GetDesired(DirStruct * result) const;

	DirStruct DesiredFacing{};  // +0x00
	DirStruct StartFacing{};    // +0x04  where the current turn began
	CDTimerClass RotationTimer; // +0x08  frames left in the turn
	DirStruct ROT{};            // +0x14  rate of turn per frame, read as a signed short

	// The facing right now.
	DirStruct Current() const;

	// Sets a new target; false when it is already the target.
	bool SetDesired(DirStruct const & facing);

	// Turns to `facing` at once: target and start both become it. False,
	// with both left alone, when the facing right now (Current's
	// arithmetic) already is `facing`. The timer is restarted on the
	// current frame with nothing left either way, which ends a turn in
	// progress where it would have ended: at the target.
	bool SetCurrent(DirStruct const & facing);

	// Whether a turn is in progress.
	bool IsRotating() const;

	// (?) The turn still to make: DesiredFacing less Current() as 16 bits,
	// with DesiredFacing's padding word, written through `result`, which
	// is answered. Named by behavior.
	DirStruct * Remaining(DirStruct * result) const;

	// Sets the rate of turn: `rate` steps of 256 a frame, 127 at most; the
	// rate's low byte becomes the high byte of ROT (a negative rate so
	// gives a negative ROT), as in the constructor.
	void SetROT(int rate);

	// Whether a turn is in progress and goes clockwise (the desired facing
	// is ahead of the start, as a signed 16-bit difference) or
	// counter-clockwise (behind it).
	bool IsRotatingCW() const;
	bool IsRotatingCCW() const;
};
