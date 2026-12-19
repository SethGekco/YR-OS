#include "facing/facingclass.h"

#include <cstdint>

#include "game/globals.h"
#include "library/delta3.h"
#include "library/library.h"

#include <cstdlib>

namespace {

// The timer arithmetic the three functions inline: frames left, or 0 once
// the frames since StartTime have used up TimeLeft. A stopped timer
// (StartTime -1) reports TimeLeft as it is, negative values included.
int Frames_Left(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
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
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the sync log's notes.
		if (Library::Delta3::Sync_Notes) {
			Library::Delta3::Note_Facing(this, static_cast<int>(facing.Raw));
		}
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

// gamemd 0x4C91E0 FacingClass::FacingClass(int)
FacingClass::FacingClass(int rateOfTurn)
{
	DesiredFacing.Raw = 0;                              // +0x00
	StartFacing.Raw = 0;                                // +0x04
	RotationTimer.StartTime = Unsorted::CurrentFrame;   // +0x08
	// (The timer's clock slot, +0x0C, is not written.)
	RotationTimer.TimeLeft = 0;                         // +0x10
	if (rateOfTurn >= 0x7F) {
		rateOfTurn = 0x7F;
	}
	// xor edx, edx; mov dh, cl: the rate's low byte, times 256.
	ROT.Raw = static_cast<unsigned short>((rateOfTurn & 0xFF) << 8); // +0x14
}

// gamemd 0x4C9300 FacingClass::SetCurrent(DirStruct const &)
bool FacingClass::SetCurrent(DirStruct const & facing)
{
	// Current (0x4C93D0) inlined: the same 16-bit arithmetic, with the
	// timer's own function (0x426630) for the first look at the time left.
	unsigned short now = DesiredFacing.Raw; // +0x00
	if (static_cast<short>(ROT.Raw) > 0 && RotationTimer.GetTimeLeft() != 0) { // +0x14, +0x08
		short const difference = static_cast<short>(DesiredFacing.Raw - StartFacing.Raw); // +0x04
		short const steps = static_cast<short>(std::abs(static_cast<int>(difference)) / static_cast<short>(ROT.Raw));
		if (steps >= 1) {
			short const left = static_cast<short>(Frames_Left(RotationTimer));
			now = static_cast<unsigned short>(
				static_cast<short>(DesiredFacing.Raw) - static_cast<short>(difference / steps) * left);
		}
	}
	bool const changed = now != facing.Raw;
	if (changed) {
		DesiredFacing = facing; // whole dwords, the padding word with them
		StartFacing = facing;
	}
	RotationTimer.StartTime = Unsorted::CurrentFrame;
	// (The clock slot, +0x0C, gets an uninitialized stack word: no data.)
	RotationTimer.TimeLeft = 0;
	return changed;
}

// gamemd 0x4C91C0 FacingClass::FacingClass()
FacingClass::FacingClass()
{
	DesiredFacing.Raw = 0;                            // +0x00
	StartFacing.Raw = 0;                              // +0x04
	RotationTimer.StartTime = Unsorted::CurrentFrame; // +0x08
	RotationTimer.TimeLeft = 0;                       // +0x10
	ROT.Raw = 0;                                      // +0x14
}

// gamemd 0x4C9680 FacingClass::SetROT(int)
void FacingClass::SetROT(int rate)
{
	if (rate >= 0x7F) {
		rate = 0x7F;
	}
	// xor edx, edx; mov dh, al: the rate's low byte, times 256.
	ROT.Raw = static_cast<unsigned short>((rate & 0xFF) << 8); // +0x14
}

// gamemd 0x4C9470 FacingClass::GetDesired(DirStruct *) const (?)
DirStruct * FacingClass::GetDesired(DirStruct * result) const
{
	*result = DesiredFacing; // the whole dword at +0x00
	return result;
}

// gamemd 0x4C9530 FacingClass::Remaining() const (?)
DirStruct * FacingClass::Remaining(DirStruct * result) const
{
	DirStruct const now = Current(); // 0x4C93D0, in line
	// Quirk: when the facing is not turning (no rate, or no frames left),
	// the word above the zero is the high half of the stack slot `push ecx`
	// made (the object's address); DesiredFacing's padding here, as when
	// it turns.
	DirStruct turn = DesiredFacing;
	turn.Raw = static_cast<unsigned short>(DesiredFacing.Raw - now.Raw);
	*result = turn;
	return result;
}

// gamemd 0x4C95D0 FacingClass::Difference(DirStruct *, DirStruct const &) const (?)
DirStruct * FacingClass::Difference(DirStruct * result, DirStruct const & other) const
{
	DirStruct const now = Current(); // 0x4C93D0, in line
	DirStruct turn;
	turn.Raw = static_cast<unsigned short>(other.Raw - now.Raw);
	turn.Padding = static_cast<unsigned short>(reinterpret_cast<std::uintptr_t>(&other) >> 16);
	*result = turn;
	return result;
}
