#pragma once

#include "ui/toggleclass.h"

// (?) A check box: a ToggleClass drawn as a box (Draw_Box style 0) whose
// inside is filled with palette colour 13, and with colour 4 over that
// while on; a left release flips it. Nothing in the executable builds one
// (no vtable names its two functions, 0x4880F0 and 0x488210, laid out
// after VectorClass's code, and nothing calls them), so the class and its
// name are chosen by behavior. The colours are indices into the palette at
// 0x87F6C4 (ShapeButtonClass::PalettePal).
class CheckBoxClass : public ToggleClass
{
public:
	using ToggleClass::ToggleClass;

	// ControlClass's drawing first (0x48E620); when it draws: the mouse
	// hidden, the box at the rectangle (Draw_Box style 0, not filled), its
	// inside (X + 1, Y + 1, Width - 1, Height - 1) filled with colour 13 on
	// DSurface::Temp, again with colour 4 while on, the mouse shown; true.
	// Otherwise false.
	bool Draw(bool forced) override;

	// A left release (bit 4 of `flags`) turns it off when on, on when off;
	// then ToggleClass's action, handed modifier 0 whatever came in.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;
};
