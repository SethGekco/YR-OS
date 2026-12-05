#include "ui/checkboxclass.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

namespace {

// Palette entry `index` of ShapeButtonClass::PalettePal (0x87F6C4): a byte
// on an 8-bit palette, else a word.
unsigned ColorOf(int index)
{
	ConvertClass const * const palette = ShapeButtonClass::PalettePal;
	if (palette->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(palette->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(palette->PaletteData)[index];
}

} // namespace

// gamemd 0x4880F0 CheckBoxClass::Draw(bool) (?)
bool CheckBoxClass::Draw(bool forced)
{
	if (!ControlClass::Draw(forced)) { // 0x48E620
		return false;
	}
	WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
	RectangleStruct const box{X, Y, Width, Height}; // +0x0C .. +0x18
	Draw_Box(&box, 0, false); // 0x4A5A50
	RectangleStruct const inside{X + 1, Y + 1, Width - 1, Height - 1};
	DSurface::Temp->FillRect(inside, ColorOf(13)); // 0x887314, slot 5
	if (IsOn) { // +0x2D
		DSurface::Temp->FillRect(inside, ColorOf(4));
	}
	WWMouseClass::Instance->ShowCursor(); // slot 4
	return true;
}

// gamemd 0x488210 CheckBoxClass::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool CheckBoxClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)modifier; // not passed on
	if ((flags & 4) != 0) { // the left release
		if (IsOn) {
			TurnOff(); // 0x723EB0
		} else {
			TurnOn(); // 0x723EA0
		}
	}
	return ToggleClass::Action(flags, key, static_cast<KeyModifier>(0)); // 0x723EC0
}
