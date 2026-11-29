#pragma once

#include "core/basicstructures.h"
#include "ui/gadgetclass.h"

// A line of text on a dialog (YRpp TextLabelClass.h): a GadgetClass (0x24
// bytes) one pixel in size, holding the text, its style and colour and the
// scrolling-animation state. Converted: the constructor (0x72A440), the
// destructor (0x72A670) and the drawing slot (0x72A4A0, since wave 25a).
class TextLabelClass : public GadgetClass
{
public:
	// A label at (x, y) with no user data, PixWidth -1 and the animation
	// off. `style` is YRpp's TextPrintType bit set.
	TextLabelClass(WideChar * text, int x, int y, int colorSchemeIndex, unsigned style);

	// Slot 0 (deleting 0x72A670): nothing of its own; GadgetClass's
	// destructor (0x4E1390) is called directly.
	~TextLabelClass() override;

	// Slot 27 (+0x6C, 0x72A4A0): nothing (false) when SkipDraw is set or
	// GadgetClass::Draw says no (it is asked first), or when there are no
	// colour schemes or the one at ColorSchemeIndex (0 for an index below 1
	// or past the last) is null. The box: X, Y, PixWidth wide (the width of
	// DSurface::Temp for a negative PixWidth), the font's LineHeight high
	// (Drawing::GetFont, handed the style, unread); when it reaches past
	// Temp's right edge it is cut there, and nothing is drawn (false) when
	// no width is left or the font has no height (the height is checked
	// only then). The colour: the scheme's BaseColor (hue, saturation,
	// value) turned into RGB, packed R | G << 8 | B << 16. With Animate,
	// AnimPos becomes 1 when it was 0, otherwise grows by the milliseconds
	// since AnimTiming over 16 (timeGetTime, unsigned); AnimTiming takes the
	// time whenever AnimPos changed, and while AnimPos is at most the text's
	// length the rules' MessageCharTyped (+0x6C4) plays (VocClass::PlayGlobal,
	// panning 0x2000, volume 1). Then OwnerDraw::DrawEditText on Temp: the
	// text, its caret at its length, the scroll in anim_dword3C, focused as
	// IsFocused (slot 22) says, no password, the background filled, AnimPos
	// going through; true.
	bool Draw(bool forced) override;

	// Slot 33 (+0x84), the one slot the class adds to GadgetClass's 33:
	// the label shows `text` from now on (the pointer is kept, not a copy).
	// Named by behavior.
	// gamemd 0x72A660 TextLabelClass::SetText(WideChar *) (?)
	virtual void SetText(WideChar * text) { Text = text; }

	void * UserData1 = nullptr;  // +0x24
	void * UserData2 = nullptr;  // +0x28
	unsigned Style = 0;          // +0x2C  YRpp TextPrintType
	WideChar * Text = nullptr;   // +0x30
	int ColorSchemeIndex = 0;    // +0x34
	int PixWidth = -1;           // +0x38
	int anim_dword3C = 0;        // +0x3C  YRpp's name
	bool SkipDraw = false;       // +0x40
	bool Animate = false;        // +0x41
	int AnimPos = 0;             // +0x44
	int AnimTiming = 0;          // +0x48
};
