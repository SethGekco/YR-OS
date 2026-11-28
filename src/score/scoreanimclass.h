#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"

class ConvertClass;
class ScoreFontClass;
class Surface;
struct SHPStruct;

// The old score screen's animations (RTTI ScoreAnimClass, ScoreTimeClass,
// ScorePrintClass; YRpp has none of them, so the field and slot names are
// chosen by behavior). The old score screen (0x68CD20, no longer reached:
// see score/scorefontclass.h) keeps them in a list it updates every tick
// (LegacyScoreClass::Animate_Score_Objs) and pauses while the game window
// is in the background. They draw on DSurface::Hidden, the page the screen
// is shown from, and what stays for good on DSurface::Alternate, the
// screen's clean copy.
//
// The timer is a CDTimerClass at +0x0C counted in SystemTimer::GetTime()
// units (16 ms) instead of frames; the bodies inline its arithmetic.

// The base, 0x1C bytes (vtable 0x7F0EDC): a position, the timer and the
// thing shown.
class ScoreAnimClass
{
public:
	// Not a game function: 0x690F30 (outside the ledger) stores the
	// position and `data` and starts the timer now with no time left.
	ScoreAnimClass(int x, int y, void const * data);

	// Slot 0 (deleting 0x690FE0; the derived ones 0x691000 and 0x691020
	// are the same body): nothing to release.
	virtual ~ScoreAnimClass();

	// Slot 1 (+0x04): stops a running timer, keeping the time it had left
	// (0 when it had run out); a stopped one is left alone.
	virtual void Pause();

	// Slot 2 (+0x08): restarts a stopped timer from now with the time it
	// kept; a running one is left alone.
	virtual void Resume();

	// Slot 3 (+0x0C): the next step when the animation is due; true when
	// it has finished (the list then deletes it). The base's entry is the
	// shared return-zero stub (0x4C9150, xor eax, eax; ret): false.
	virtual bool Update(Surface * surface);

	int XPos;             // +0x04
	int YPos;             // +0x08
	CDTimerClass Timer;   // +0x0C
	void const * Data;    // +0x18
};

// A looping shape animation (vtable 0x7F0EC8, 0x2C bytes): Data is the
// shape.
class ScoreTimeClass : public ScoreAnimClass
{
public:
	// Not a game function: 0x690BB0 (outside the ledger) stores these and
	// starts at stage 0 with the timer due at once.
	ScoreTimeClass(int x, int y, SHPStruct const * shape, int stages, int delay, ConvertClass * convert);

	// gamemd 0x691000 ScoreTimeClass::~ScoreTimeClass() (deleting)
	~ScoreTimeClass() override = default;

	// Slot 3: when the timer has run out it starts again with Delay, the
	// stage moves on (back to 0 at Stages) and that frame of the shape is
	// drawn at the position on DSurface::Hidden and DSurface::Alternate
	// (CC_Draw_Shape within each surface's rectangle, flag 0x400, full
	// brightness, through Convert). Never finished: false. `surface` is
	// not read.
	bool Update(Surface * surface) override;

	int Stage = 0;                    // +0x1C  the frame drawn last
	int Stages = 0;                   // +0x20
	int Delay = 0;                    // +0x24  ticks between frames
	ConvertClass * Convert = nullptr; // +0x28
};

// A line of text typed out a character at a time (vtable 0x7F0EB4, 0x2C
// bytes): Data is the text.
class ScorePrintClass : public ScoreAnimClass
{
public:
	// Not a game function: 0x690D10 (outside the ledger) stores these and
	// starts at stage 0 with the timer due at once.
	ScorePrintClass(WideChar const * text, int x, int y, ScoreFontClass * font, bool plain);

	// gamemd 0x691020 ScorePrintClass::~ScorePrintClass() (deleting)
	~ScorePrintClass() override = default;

	// Slot 3: Printing is set first. When the timer has run out it starts
	// again with 2 ticks; a stage beyond the text's length (compared
	// unsigned) after more than two passes over its end finishes (true).
	// Otherwise, unless Plain, the line's background is copied back to
	// DSurface::Hidden from DSurface::Alternate (from 8 left of the
	// position, not below 0, as wide as the text and 10 more, Font's
	// Height high); then the characters up to the stage (the low byte of
	// each, sign-extended) are drawn on Hidden through Font's DrawChar
	// (slot 4), the one at the stage as frame 3n, the one before it as 3n
	// + 1 and the older ones (every one when Plain) as 3n + 2, which is
	// also drawn on DSurface::Alternate; the pen moves by Font's
	// GetCharWidth (slot 1) and one. Reaching the text's end counts a
	// pass. The stage moves on by one; false. `surface` is not read.
	bool Update(Surface * surface) override;

	int Stage = 0;                   // +0x1C  the characters typed
	int Passes = 0;                  // +0x20  updates that reached the text's end
	bool Plain = false;              // +0x24  no fade, no background copy
	ScoreFontClass * Font = nullptr; // +0x28

	// (?) Set by every update of a typed line, cleared by every round of
	// the animations (LegacyScoreClass::Animate_Score_Objs): whether a
	// line was typed in the last round (0xB05584). Named by behavior.
	static bool Printing;
};
