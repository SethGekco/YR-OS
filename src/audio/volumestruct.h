#pragma once
#include "platform/systemcall.h"

// A level of the sound system (a volume, a panning) that moves toward a
// target value over time (YRpp VocClass.h names the structure VolumeStruct
// and leaves its fields unknown; the field and method names here are
// chosen by behavior (?)). Levels are 16.16 fixed point: the value a
// caller sets is shifted left by 16. The clock is Game::AudioGetTime
// (0x4093B0). 0x28 bytes: the event's description carries one at +0x18, a
// playing event three in a row at +0xB8.
struct VolumeStruct
{
	enum : unsigned
	{
		Immediate = 0x1, // a new target is reached by the next Update at once
		Changed = 0x2,   // Update moved the level (nothing here clears it)
	};

	// Starts the level at `level`: no flags but Immediate, the clock
	// stamped, the default pace (0x10624D a tick, at most 1000 ticks a
	// step), then one Update, which brings Current to the target and
	// flags Changed unless the old Current already was that value
	// (Current itself is not written before the Update: storage that is
	// not zero-filled first keeps whatever it held as the start).
	void OPENYR_FASTCALL Init(int level);

	// Asks for `level` at once: Immediate is set and the target changed;
	// Current follows on the next Update.
	void OPENYR_FASTCALL Set(int level);

	// (?) Immediate set alone (the target kept): the next Update jumps.
	// Nothing calls it (0x407160, between Set and Fade). Named by
	// behavior.
	void SetImmediate();

	// (?) Whether Current has not reached Target yet (setne). Nothing
	// calls it (0x407090, before WaitForTarget). Named by behavior.
	bool IsMoving() const;

	// Asks for `level` gradually: Immediate is cleared; when the level is
	// at rest (target reached) the clock is stamped so the move starts
	// now.
	void OPENYR_FASTCALL Fade(int level);

	// Fade(0).
	void FadeOut();

	// (?) Fade(0x4000): to the full level. Nothing calls it (0x407060).
	// Named by behavior.
	void FadeIn();

	// Sets the pace: the level moves `range` (shifted left by 16) in
	// `duration` ticks, and one Update never counts more than `duration`
	// ticks (`durationHigh` is the high half of that 64-bit bound).
	void OPENYR_FASTCALL SetRate(int range, unsigned duration, unsigned durationHigh);

	// Moves Current toward Target: 0 when it is there already; otherwise
	// 1 with Changed set, after either jumping to the target (Immediate)
	// or moving Step times the ticks since the last Update (no more than
	// Duration of them), stopping at the target.
	int Update();

	// The level that was asked for last (the target's integer part).
	unsigned GetTarget() const;

	// (?) Waits for the level: while Current has not reached Target the
	// game is serviced (Game::CallBack), for at most Duration ticks of the
	// audio clock (Game::AudioGetTime, 64-bit unsigned comparisons). The
	// scenario loaders call it on a level set's volume. Named by behavior.
	void WaitForTarget();

	unsigned Flags = 0;              // +0x00
	int Current = 0;                 // +0x04  16.16
	int Target = 0;                  // +0x08  16.16
	int Step = 0;                    // +0x0C  16.16 per tick
	unsigned long long Duration = 0; // +0x10  the most ticks one Update counts
	unsigned long long LastTime = 0; // +0x18  the clock at the last Update
	int unknown_20 = 0;              // +0x20
	int unknown_24 = 0;              // +0x24
};

// (?) The three levels of a playing event (+0xB8 of AudioEventTag), 0x78
// bytes. Named by behavior; what the middle one drives is not known from
// the converted code.
struct AudioLevelsTag
{
	// Volume starts at 0x4000 and moves 0x4000 a 1000 ticks, the middle
	// level at 100 moving 10 a 1000 ticks, Pan at 0x2000 (the centre)
	// moving 0x4000 a 1000 ticks; Volume is then set to 0x4000 again
	// (which makes it Immediate).
	void Init();

	// (?) Updates the three levels, one after the other. Named by behavior.
	void Update();

	// (?) Whether any of the three is flagged Changed. Named by behavior.
	bool AnyChanged() const;

	// (?) Clears the Changed flag of all three. Named by behavior.
	void ClearChanged();

	// (?) Scales these levels by `other`'s, at once (each new target is
	// Set and Updated): the volume becomes the product of the two whole
	// parts shifted right by 14 (0x4000 is full), the middle level the
	// product of the two whole parts over 100, and the panning moves by
	// `other`'s distance from the centre (0x2000), held to 0 .. 0x4000.
	// `other` arrives in EDX. Named by behavior. With `other`'s panning at
	// the centre this one's is only Updated.
	void OPENYR_FASTCALL Combine(AudioLevelsTag const & other);

	// (?) `percent` hundredths of the middle level's whole part (its
	// Current, shifted right by 16, times `percent`, over 100, signed).
	// Named by behavior; the percentage arrives in EDX.
	int OPENYR_FASTCALL ScaleByMiddle(int percent) const;

	VolumeStruct Volume;     // +0x00  0 .. 0x4000
	VolumeStruct unknown_28; // +0x28  starts at 100
	VolumeStruct Pan;        // +0x50  0 (left) .. 0x4000 (right)
	// (?) Eight bytes more: the levels are 0x80 bytes in a channel and an
	// event; nothing converted reads them.
	int unknown_78 = 0;      // +0x78
	int unknown_7C = 0;      // +0x7C
};
