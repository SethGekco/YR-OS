#include "ui/staticbuttonclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"

#include <cstring>
#include <new>

namespace {

// wcslen (0x7CA405).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x6C65D0 StaticButtonClass::StaticButtonClass()
StaticButtonClass::StaticButtonClass() : GadgetClass(0, 0, 0, 0, 0, false)
{
}

// gamemd 0x6C6540 StaticButtonClass::StaticButtonClass(unsigned, wchar_t const *, unsigned, int, int, int, int)
// The Buffer member is made empty (0x43AD00) after GadgetClass (0x4E12F0).
StaticButtonClass::StaticButtonClass(unsigned, WideChar const * text, unsigned style, int x, int y, int width,
	int height)
	: GadgetClass(x, y, width, height, 0, false), Style(style)
{
	SetText(text, false);
	if (width == -1 || height == -1) {
		// Drawing::GetFont gets the style in ECX in the executable and
		// does not read it.
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0
		if (width == -1) {
			Width = font->GetTextWidth(Text, 0); // 0x433ED0; +0x14
		}
		if (height == -1) {
			Height = font->LineHeight; // +0x18; the font's +0x1C
		}
	}
}

// gamemd 0x6C6610 StaticButtonClass::~StaticButtonClass()
// gamemd 0x6C6880 StaticButtonClass::~StaticButtonClass() (deleting)
StaticButtonClass::~StaticButtonClass()
{
	if (Text != nullptr) {        // +0x30
		::operator delete(Text); // 0x7C8B3D; the pointer is left as it is
	}
	// Then Buffer::~Buffer (0x43AE50) on +0x24 and
	// GadgetClass::~GadgetClass (0x4E1390).
}

// gamemd 0x6C6640 StaticButtonClass::Draw(bool) (?)
bool StaticButtonClass::Draw(bool forced)
{
	if (!GadgetClass::Draw(forced)) { // 0x4E1550
		return false;
	}
	DrawBackground(); // slot 34
	DrawText(Text);   // slot 35
	return true;
}

// gamemd 0x6C6680 StaticButtonClass::SetText(wchar_t const *, bool) (?)
void StaticButtonClass::SetText(WideChar const * text, bool resize)
{
	if (Text != nullptr) {
		::operator delete(Text); // 0x7C8B3D
		Text = nullptr;
	}
	if (text != nullptr) {
		int const length = WideLength(text); // 0x7CA405
		Text = static_cast<WideChar *>(::operator new(static_cast<std::size_t>(length) * 2 + 2, std::nothrow));
		if (Text != nullptr) {
			// wcscpy (0x7CA489).
			std::memcpy(Text, text, (static_cast<std::size_t>(length) + 1) * sizeof(WideChar));
		}
	}
	MarkRedraw(); // slot 18
	if (resize && Text != nullptr) {
		DrawBackground(); // slot 34
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0 (the style in ECX, not read)
		Width = font->GetTextWidth(Text, 0);       // 0x433ED0
		Height = font->LineHeight;                  // the font's +0x1C
		// A temporary empty Buffer (0x43AD00) assigned (0x43AE10: the old
		// block freed when it was the gadget's own) and destroyed.
		Background = Buffer(nullptr, 0);
	}
}

// gamemd 0x6C6740 StaticButtonClass::DrawBackground() (?)
void StaticButtonClass::DrawBackground()
{
	if (Background.Block == nullptr) { // +0x24
		if (Width > 0 && Height > 0) {
			// Buffer::Buffer(int) (0x43ADC0) run over the member without
			// its destructor; the destructor run here first does nothing
			// (no block). The size is DSurface::Temp's bytes per pixel
			// (slot 28) times the height and the width.
			int const size = DSurface::Temp->GetBytesPerPixel() * Height * Width;
			Background.~Buffer();
			new (&Background) Buffer(size);
			if (Background.Block == nullptr) {
				return;
			}
			RectangleStruct const rect{X, Y, Width, Height};
			Drawing::SaveRect(DSurface::Temp, rect, Background); // 0x4371D0
		}
		if (Background.Block == nullptr) {
			return;
		}
	}
	RectangleStruct const rect{X, Y, Width, Height};
	Drawing::RestoreRect(DSurface::Temp, rect, Background); // 0x437290
}

// gamemd 0x6C67F0 StaticButtonClass::DrawText(wchar_t const *) (?)
void StaticButtonClass::DrawText(WideChar const * text)
{
	if (Text == nullptr) { // +0x30: the gadget's own text, not `text`
		return;
	}
	int x = X;
	if ((Style & 0x100) != 0) {
		x += Width / 2;
	}
	if ((Style & 0x200) != 0) {
		x += Width - 1;
	}
	int const scheme = GetColorScheme(); // 0x4E12D0
	Point2D const position{x, Y};
	RectangleStruct whole;
	DSurface::Temp->GetRect(&whole); // slot 30
	Point2D result;
	Fancy_Text_Print_Wide(&result, text, DSurface::Temp, &whole, &position, ColorScheme::Array.Items[scheme], nullptr,
		Style); // 0x4A61C0
}
