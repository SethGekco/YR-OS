#pragma once

// The tour screens' frame (wave 24w): an animation of the shell's engine
// that draws the main menu's frame (OwnerDraw::DrawFrame) around them.

#include "shell/msanim.h"

// (?) The shell frame as an animation (RTTI MSFrameAnim, vtable 0x7F7104,
// nine slots, 0x1C bytes; made by the tour's selection screen). Named by
// behavior where marked (?).
class MSFrameAnim : public MSAnim
{
public:
	// (?) The constructor (0x767E90): X and Y 0, hidden, the timer started
	// now (TimeLeft 0; its Clock word not written), the vtable 0x7F7104.
	MSFrameAnim();

	// Slot 0 (0x769BD0, deleting; the plain one 0x767EC0 is not a ledger
	// function): the vtable store and MSAnim's destructor (0x5CB6C0).
	~MSFrameAnim() override;

	// Slot 4 (0x767ED0): when DrawOnUpdate, the frame drawn on `surface`
	// within `dirty` (OwnerDraw::DrawFrame, without the buttons); false.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5 (0x767EF0): when DrawOnDraw, the frame drawn on `surface`
	// within a copy of `clip`, or the whole surface (0, 0, its width and
	// height: slots 31 and 32) without one (OwnerDraw::DrawFrame, without
	// the buttons).
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6 (0x767F80): (0, 0, 640, 480) into `result`; answers it.
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// (?) The bytes the two slots test (0x8487BC and 0x8487BD in the
	// executable's data, both 1; nothing writes them). Named by behavior.
	static bool DrawOnUpdate; // 0x8487BC
	static bool DrawOnDraw;   // 0x8487BD
};
