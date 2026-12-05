#pragma once

#include "core/basicstructures.h"

// (?) A bar drawn on DSurface::Temp that fills with a fraction from 0 to
// 1: horizontal when wider than high, vertical otherwise, with a one-pixel
// border when it has a border colour. No vtable; at least 0x34 bytes.
// Nothing in the executable calls its functions (0x42E0B0 .. 0x42E40F,
// between Base64Straw and RectangleStruct's constructor), so the class's
// name and the names of its fields are chosen by behavior (?); the
// offsets are the executable's. The colours are indices into the palette
// at 0x87F6C4 (ShapeButtonClass::PalettePal).
class ProgressBarClass
{
public:
	// The place and the three colours; nothing drawn yet (Value and
	// DrawnValue 0, IsDrawn false). The word at +0x1C is not written.
	ProgressBarClass(int x, int y, int width, int height, int barColor, int backColor, int borderColor);

	// Whether the bar is wider than high.
	bool IsHorizontal() const;

	// Takes `value` as the bar's fraction, then draws the bar (Redraw)
	// unless it is drawn and `value` is less than 0.1 above what it was
	// drawn with. Answers whether it drew.
	bool Update(double value);

	// The border alone (nothing for border colour 0).
	void DrawBorder() const;

	// The bar with its mouse cursor hidden: the border, the filled part
	// in BarColor and the rest in BackColor (both inside the border when
	// there is one); then the value drawn is noted.
	void Redraw();

	RectangleStruct Rect;   // +0x00
	int BarColor;           // +0x10
	int BackColor;          // +0x14
	int BorderColor;        // +0x18  0: no border
	int unknown_1C = 0;     // +0x1C  not written by the constructor
	double Value;           // +0x20
	double DrawnValue;      // +0x28
	bool IsDrawn;           // +0x30
};
