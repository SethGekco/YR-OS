// (?) ProgressBarClass (wave 26, lower range): a bar unreachable in gamemd.

#include "ui/progressbarclass.h"

#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

namespace {

// Not a game function: the palette entry of `index` in the palette at
// 0x87F6C4, a byte or a word by its pixel size (+0x04, +0x174), written
// out each time.
unsigned ColorOf(int index)
{
	ConvertClass const * const palette = ShapeButtonClass::PalettePal; // 0x87F6C4
	if (palette->BytesPerPixel == 1) {
		return static_cast<unsigned char const *>(palette->PaletteData)[index];
	}
	return static_cast<unsigned short const *>(palette->PaletteData)[index];
}

} // namespace

// gamemd 0x42E0B0 ProgressBarClass::ProgressBarClass(int, int, int, int, int, int, int) (?)
ProgressBarClass::ProgressBarClass(int x, int y, int width, int height, int barColor, int backColor,
	int borderColor)
	: Rect{x, y, width, height}, BarColor(barColor), BackColor(backColor), BorderColor(borderColor),
	  Value(0.0), DrawnValue(0.0), IsDrawn(false)
{
}

// gamemd 0x42E100 ProgressBarClass::IsHorizontal() const (?)
bool ProgressBarClass::IsHorizontal() const
{
	return Rect.Height < Rect.Width; // +0x0C, +0x08
}

// gamemd 0x42E110 ProgressBarClass::Update(double) (?)
bool ProgressBarClass::Update(double value)
{
	Value = value; // +0x20
	// fcomp against 0.1 (0x7E3860), C0 tested: unordered (a NaN) counts as
	// less, so a NaN does not draw a drawn bar.
	if (IsDrawn && !(FPU::Chop_Subtract(value, DrawnValue) >= 0.1)) { // +0x30, +0x28
		return false;
	}
	Redraw(); // 0x42E1C0
	return true;
}

// gamemd 0x42E150 ProgressBarClass::DrawBorder() const (?)
void ProgressBarClass::DrawBorder() const
{
	if (BorderColor != 0) { // +0x18
		RectangleStruct const outline = Rect; // a copy
		DSurface::Temp->DrawRect(&outline, ColorOf(BorderColor)); // 0x887314, slot 22
	}
}

// gamemd 0x42E1C0 ProgressBarClass::Redraw() (?)
void ProgressBarClass::Redraw()
{
	WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
	if (BorderColor != 0) {
		RectangleStruct const outline{Rect.X, Rect.Y, Rect.Width, Rect.Height}; // 0x42E410
		DSurface::Temp->DrawRect(&outline, ColorOf(BorderColor)); // slot 22
	}
	int x = Rect.X;
	int y = Rect.Y;
	int width = Rect.Width;
	int height = Rect.Height;
	if (BorderColor != 0) {
		++x;
		++y;
		width -= 2;
		height -= 2;
	}
	int const along = Rect.Width > Rect.Height ? width : height;
	int const filled = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(along), Value)); // 0x7C5F00
	if (filled > 0) {
		if (Rect.Height < Rect.Width) {
			RectangleStruct const bar{x, y, filled, height};
			DSurface::Temp->FillRect(bar, ColorOf(BarColor)); // slot 5
		} else {
			// Quirk kept: a vertical bar's filled part starts `filled`
			// rows down and is the whole inner height tall.
			RectangleStruct const bar{x, y + filled, width, height};
			DSurface::Temp->FillRect(bar, ColorOf(BarColor));
		}
	}
	// Quirk kept: the rest is drawn while the inner width (not the length
	// along the bar) exceeds the filled part, in either direction.
	if (width - filled > 0) {
		if (Rect.Height < Rect.Width) {
			// Quirk kept: the whole inner width wide, from the filled
			// part's end (past the bar's right edge).
			RectangleStruct const rest{x + filled, y, width, height};
			DSurface::Temp->FillRect(rest, ColorOf(BackColor)); // +0x14
		} else {
			RectangleStruct const rest{x, y, width, filled - 1};
			DSurface::Temp->FillRect(rest, ColorOf(BackColor));
		}
	}
	WWMouseClass::Instance->ShowCursor(); // slot 4
	DrawnValue = Value; // +0x28
	IsDrawn = true;     // +0x30
}
