#include "ui/textlabelclass.h"

#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "runtime/color.h"
#include "ui/ownerdraw.h"

// gamemd 0x72A440 TextLabelClass::TextLabelClass(wchar_t*, int, int, int, TextPrintType)
TextLabelClass::TextLabelClass(WideChar * text, int x, int y, int colorSchemeIndex, unsigned style)
	: GadgetClass(x, y, 1, 1, 0, false)
	, Style(style)
	, Text(text)
	, ColorSchemeIndex(colorSchemeIndex)
{
	// The original stores the vtable pointer and zeroes the other fields,
	// which the member initializers do.
}

// gamemd 0x72A670 TextLabelClass::~TextLabelClass() (deleting)
TextLabelClass::~TextLabelClass() = default;

// gamemd 0x72A4A0 TextLabelClass::Draw(bool) (?)
bool TextLabelClass::Draw(bool forced)
{
	if (SkipDraw) { // +0x40
		return false;
	}
	if (!GadgetClass::Draw(forced)) { // 0x4E1550
		return false;
	}
	int const count = ColorScheme::Array.Count; // 0xB054E0
	if (count == 0) {
		return false;
	}
	int index = ColorSchemeIndex; // +0x34
	if (index <= 0 || index >= count) {
		index = 0;
	}
	ColorScheme const * const scheme = ColorScheme::Array.Items[index]; // 0xB054D4
	if (scheme == nullptr) {
		return false;
	}
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0 (handed Style, unread)

	// The box: Temp's width asked once for a negative PixWidth and once
	// more for the right edge (slot 31); the height is checked only when
	// the box is cut there.
	RectangleStruct rect{X, Y, PixWidth, 0}; // +0x0C, +0x10, +0x38
	if (rect.Width < 0) {
		rect.Width = DSurface::Temp->GetWidth(); // 0x887314; slot 31
	}
	rect.Height = font->LineHeight; // +0x1C
	int const over = rect.X + rect.Width - DSurface::Temp->GetWidth();
	if (over > 0) {
		rect.Width -= over;
		if (rect.Width <= 0 || rect.Height <= 0) {
			return false;
		}
	}

	// The scheme's hue, saturation and value (+0x308) in RGB, the bytes
	// packed in order (no RGB_To_Int).
	HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B};
	ColorStruct rgb;
	hsv.ToRgb(&rgb); // 0x517440
	unsigned const color = static_cast<unsigned>(rgb.R) | (static_cast<unsigned>(rgb.G) << 8)
		| (static_cast<unsigned>(rgb.B) << 16);
	int length = 0; // wcslen 0x7CA405 of Text (+0x30)
	while (Text[length] != 0) {
		++length;
	}

	if (Animate) { // +0x41
		unsigned const now = Platform_TimeGetTime(); // timeGetTime (0x7E1530)
		int const previous = AnimPos; // +0x44
		if (previous == 0) {
			AnimPos = 1;
		} else {
			AnimPos = static_cast<int>(((now - static_cast<unsigned>(AnimTiming)) >> 4) + static_cast<unsigned>(previous)); // +0x48
		}
		if (previous != AnimPos) {
			AnimTiming = static_cast<int>(now);
		}
		if (AnimPos <= length) {
			VocClass::PlayGlobal(RulesClass::Instance->MessageCharTyped, 0x2000, 1.0f, nullptr); // 0x8871E0, +0x6C4; 0x750920
		}
	}

	bool const focused = IsFocused(); // slot 22
	OwnerDraw::DrawEditText(DSurface::Temp, &rect, Text, length, font, color, &anim_dword3C,
		focused, false, true, AnimPos); // 0x623880
	return true;
}
