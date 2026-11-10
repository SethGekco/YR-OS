#pragma once

#include "core/basicstructures.h"
#include "ui/gadgetclass.h"

// A line of text on a dialog (YRpp TextLabelClass.h): a GadgetClass (0x24
// bytes) one pixel in size, holding the text, its style and colour and the
// scrolling-animation state. Converted: the constructor (0x72A440); the
// drawing slot is not.
class TextLabelClass : public GadgetClass
{
public:
	// A label at (x, y) with no user data, PixWidth -1 and the animation
	// off. `style` is YRpp's TextPrintType bit set.
	TextLabelClass(WideChar * text, int x, int y, int colorSchemeIndex, unsigned style);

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
