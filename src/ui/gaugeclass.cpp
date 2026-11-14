#include "ui/gaugeclass.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

namespace {

// The pixel of palette entry `index` in FileSystem's PALETTE_PAL
// (0x87F6C4): a byte of its table at 1 byte a pixel, else a word.
unsigned PalettePixel(int index)
{
	ConvertClass const * const convert = ShapeButtonClass::PalettePal;
	if (convert->BytesPerPixel == 1) {
		return static_cast<unsigned char const *>(convert->PaletteData)[index];
	}
	return static_cast<unsigned short const *>(convert->PaletteData)[index];
}

// DSurface::Temp's slot 5 (+0x14).
void Fill(RectangleStruct const & rect, unsigned color)
{
	DSurface::Temp->FillRect(rect, color);
}

} // namespace

// gamemd 0x4E2500 GaugeClass::GaugeClass(unsigned int, int, int, int, int)
GaugeClass::GaugeClass(unsigned id, int x, int y, int width, int height)
	: ControlClass(id, x, y, width, height, 7u, true)
{
	// SetMaximum(255) inline; its redraw through the vtable's slot 18
	// (call [0x7E93CC]), GadgetClass::MarkRedraw. The executable compares
	// against what the memory held; here the field starts at 0.
	if (MaxValue != 0xFF) {
		MaxValue = 0xFF;
		GadgetClass::MarkRedraw();
	}
	// SetValue(0) inline: 0, or the maximum when that is negative.
	int value = 0;
	if (MaxValue < 0) {
		value = MaxValue;
	}
	if (value != CurrentValue) {
		CurrentValue = value;
		MarkRedraw(); // slot 18
	}
	HasThumb = true;
	IsHorizontal = width > height;
	IsColorized = true;
	ClickDiff = 0;
}

// gamemd 0x5581A0 GaugeClass::GaugeClass(GaugeClass&) (?)
GaugeClass::GaugeClass(GaugeClass & other)
	: ControlClass(other) // 0x48E570
	, IsColorized(other.IsColorized)
	, HasThumb(other.HasThumb)
	, IsHorizontal(other.IsHorizontal)
	, MaxValue(other.MaxValue)
	, CurrentValue(other.CurrentValue)
	, ClickDiff(other.ClickDiff)
{
}

// gamemd 0x4E30D0 GaugeClass::~GaugeClass()
GaugeClass::~GaugeClass() = default;

// gamemd 0x4E2580 GaugeClass::SetMaximum(int)
bool GaugeClass::SetMaximum(int value)
{
	if (value != MaxValue) {
		MaxValue = value;
		MarkRedraw(); // slot 18
		return true;
	}
	return false;
}

// gamemd 0x4E25A0 GaugeClass::SetValue(int)
bool GaugeClass::SetValue(int value)
{
	if (value < 0) {
		value = 0;
	} else if (value > MaxValue) {
		value = MaxValue;
	}
	if (value != CurrentValue) {
		CurrentValue = value;
		MarkRedraw(); // slot 18
		return true;
	}
	return false;
}

// gamemd 0x4E30A0 GaugeClass::GetValue()
int GaugeClass::GetValue()
{
	return CurrentValue;
}

// gamemd 0x4E30B0 GaugeClass::SetThumb(bool)
void GaugeClass::SetThumb(bool value)
{
	HasThumb = value;
}

// gamemd 0x4E30C0 GaugeClass::GetThumbPixel()
int GaugeClass::GetThumbPixel()
{
	return 4;
}

// gamemd 0x4E25D0 GaugeClass::PixelToValue(int)
int GaugeClass::PixelToValue(int pixel)
{
	int length;
	if (IsHorizontal) {
		pixel += -1 - X;
		length = Width;
	} else {
		pixel += -1 - Y;
		length = Height;
	}
	length -= 2;
	if (pixel < 0) {
		pixel = 0;
	} else if (pixel > length) {
		pixel = length;
	}
	// fild, fidiv, fimul, _ftol (0x7C5F00).
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(pixel, length), MaxValue));
}

// gamemd 0x4E2650 GaugeClass::ValueToPixel(int)
int GaugeClass::ValueToPixel(int value)
{
	int length;
	int origin;
	if (IsHorizontal) {
		length = Width;
		origin = X;
	} else {
		length = Height;
		origin = Y;
	}
	// fild value, fidiv MaxValue, times (length - 2), fiadd origin, _ftol.
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Divide(value, MaxValue), length - 2), origin));
}

// gamemd 0x4E29A0 GaugeClass::DrawThumb()
void GaugeClass::DrawThumb()
{
	int pixel = ValueToPixel(CurrentValue); // slot 41
	if (pixel + 4 > ValueToPixel(MaxValue)) {
		pixel = ValueToPixel(MaxValue) - 2;
	}
	// Quirk: X for both orientations.
	if (pixel < X) {
		pixel = X;
	}
	RectangleStruct rect;
	if (IsHorizontal) {
		rect = {pixel, Y, 4, Height};
	} else {
		rect = {X, pixel, Width, 4};
	}
	Draw_Box(&rect, 1, true);
}

// gamemd 0x4E2690 GaugeClass::Draw(bool)
bool GaugeClass::Draw(bool forced)
{
	if (!ControlClass::Draw(forced)) {
		return false;
	}
	WWMouseClass::Instance->func_20({X, Y, Width, Height}); // slot 8
	RectangleStruct box = {X, Y, Width, Height};
	Draw_Box(&box, 0, true);
	if (IsColorized) {
		int const pixel = ValueToPixel(CurrentValue); // slot 41
		// The scheme and its shade are read before the edge test.
		int const shade = ColorScheme::Array.Items[GetColorScheme()]->MainShadeIndex; // 0xB054D4; +0x330
		if (IsHorizontal) {
			if (pixel >= X + 1) {
				Fill({X + 1, Y + 1, pixel - X - 1, Height - 2}, PalettePixel(shade));
			}
		} else if (pixel >= Y + 1) {
			Fill({X + 1, Y + 1, Width - 2, pixel - Y - 1}, PalettePixel(shade));
		}
	}
	if (HasThumb) {
		DrawThumb(); // slot 39
	}
	WWMouseClass::Instance->CallFunc10(); // slot 9
	return true;
}

// gamemd 0x4E2830 GaugeClass::Action(unsigned int, unsigned int *, KeyModifier)
bool GaugeClass::Action(unsigned flags, unsigned * key, KeyModifier)
{
	if (!HasThumb) {
		return false;
	}
	StickyProcess(flags); // slot 30
	unsigned const press = flags & static_cast<unsigned>(GadgetFlag::LeftPress);
	bool const held = (flags & static_cast<unsigned>(GadgetFlag::LeftHeld)) != 0 && StuckOn == this; // 0x8B3E88
	if (press == 0 && !held) {
		return ControlClass::Action(flags & ~static_cast<unsigned>(GadgetFlag::LeftHeld), key, KeyModifier::None);
	}
	WWMouseClass * const mouse = WWMouseClass::Instance;
	auto along = [&]() { return IsHorizontal ? mouse->GetX() : mouse->GetY(); }; // slots 11, 12
	if (press != 0) {
		int const thumb = ValueToPixel(CurrentValue); // slot 41
		int const at = along();
		ClickDiff = 0;
		if (at > thumb) {
			int const into = at - thumb;
			if (into < GetThumbPixel()) { // slot 38
				ClickDiff = into;
			}
		}
		if (PixelToValue(along() - ClickDiff) < CurrentValue) { // slot 40
			while (ClickDiff > 0) {
				--ClickDiff;
				if (PixelToValue(along() - ClickDiff) >= CurrentValue) {
					break;
				}
			}
		}
	}
	if (SetValue(PixelToValue(along() - ClickDiff))) { // slots 40, 35
		return ControlClass::Action(flags, key, KeyModifier::None);
	}
	ControlClass::Action(0, key, KeyModifier::None);
	*key = 0;
	return true;
}

// gamemd 0x4E2A50 TriColorGaugeClass::TriColorGaugeClass(unsigned int, int, int, int, int)
TriColorGaugeClass::TriColorGaugeClass(unsigned id, int x, int y, int width, int height)
	: GaugeClass(id, x, y, width, height)
{
	RedLimit = 0;
	YellowLimit = 0;
}

// gamemd 0x4E30F0 TriColorGaugeClass::~TriColorGaugeClass()
TriColorGaugeClass::~TriColorGaugeClass() = default;

// gamemd 0x4E2AF0 TriColorGaugeClass::SetRedLimit(int)
bool TriColorGaugeClass::SetRedLimit(int value)
{
	if (value > -1 && value < MaxValue) {
		RedLimit = value;
		MarkRedraw(); // slot 18
		return true;
	}
	return false;
}

// gamemd 0x4E2B20 TriColorGaugeClass::SetYellowLimit(int)
bool TriColorGaugeClass::SetYellowLimit(int value)
{
	if (value > -1 && value < MaxValue) {
		YellowLimit = value;
		MarkRedraw(); // slot 18
		return true;
	}
	return false;
}

// gamemd 0x4E2B50 TriColorGaugeClass::Draw(bool)
bool TriColorGaugeClass::Draw(bool forced)
{
	if (!GaugeClass::Draw(forced)) {
		return false;
	}
	WWMouseClass::Instance->func_20({X, Y, Width, Height}); // slot 8
	RectangleStruct box = {X, Y, Width, Height};
	Draw_Box(&box, Disabled ? 1 : 0, true);
	int const red = ValueToPixel(RedLimit);       // slot 41
	int const yellow = ValueToPixel(YellowLimit);
	int const value = ValueToPixel(CurrentValue);
	unsigned const redColor = 6;
	unsigned const yellowColor = 5;
	unsigned const greenColor = 3;
	// The rectangles as the executable builds them; the second and third
	// bands' positions and sizes mix screen and gauge coordinates (quirks,
	// kept).
	if (CurrentValue <= RedLimit) {
		if (IsHorizontal) {
			Fill({X + 1, Y + 1, value - X + 1, Height - 2}, PalettePixel(redColor));
		} else {
			Fill({X + 1, Y + 1, Width - 2, value - Y + 1}, PalettePixel(redColor));
		}
	} else if (CurrentValue <= YellowLimit) {
		if (IsHorizontal) {
			Fill({X + 1, Y + 1, red - X + 1, Height - 2}, PalettePixel(redColor));
			Fill({red - X + 1, Y + 1, value - X - 1, Height - 2}, PalettePixel(yellowColor));
		} else {
			Fill({X + 1, Y + 1, Width - 2, red - Y + 1}, PalettePixel(redColor));
			Fill({X + 1, red - Y + 1, X + Width - 2, value - Y + 1}, PalettePixel(yellowColor));
		}
	} else if (CurrentValue <= MaxValue) {
		if (IsHorizontal) {
			Fill({X + 1, Y + 1, red - X + 1, Height - 2}, PalettePixel(redColor));
			Fill({red, Y + 1, yellow - X + 1, Height - 2}, PalettePixel(yellowColor));
			Fill({yellow, Y + 1, value - X + 1, Height - 2}, PalettePixel(greenColor));
		} else {
			Fill({X + 1, Y + 1, Width - 2, red - Y + 1}, PalettePixel(redColor));
			Fill({X + 1, red, Width - 2, yellow - Y + 1}, PalettePixel(yellowColor));
			Fill({X + 1, yellow, Width - 2, value - Y + 1}, PalettePixel(greenColor));
		}
	}
	if (HasThumb) {
		DrawThumb(); // slot 39
	}
	WWMouseClass::Instance->CallFunc10(); // slot 9
	return true;
}
