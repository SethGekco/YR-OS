#include "ui/textbuttonclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "lighting/lightconvertclass.h"
#include "graphics/surface.h"

// gamemd 0x71FFB0 TextButtonClass::TextButtonClass()
TextButtonClass::TextButtonClass() : ToggleClass(0, 0, 0, 0, 0)
{
}

// gamemd 0x71FF20 TextButtonClass::TextButtonClass(unsigned, WideChar const *, unsigned, int, int, int, int, bool, bool)
TextButtonClass::TextButtonClass(unsigned id, WideChar const * text, unsigned style, int x, int y, int width,
	int height, bool outlined, bool bare)
	: ToggleClass(id, x, y, width, height), Outlined(outlined), Bare(bare), Text(text), Style(style)
{
	if (width == -1 || height == -1) {
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0
		if (width == -1) {
			Width = font->GetTextWidth(Text, 0) + 8; // 0x433ED0; +0x14
		}
		if (height == -1) {
			Height = font->LineHeight + 2; // +0x18; the font's +0x1C
		}
	}
}

// gamemd 0x720210 TextButtonClass::~TextButtonClass() (deleting)
TextButtonClass::~TextButtonClass()
{
	// GadgetClass::~GadgetClass (0x4E1390), called directly.
}

// gamemd 0x71FFE0 TextButtonClass::Draw(bool) (?)
bool TextButtonClass::Draw(bool forced)
{
	if (!ControlClass::Draw(forced)) { // 0x48E620
		return false;
	}
	DrawBackground(); // slot 36
	DrawText(Text);   // slot 37
	return true;
}

// gamemd 0x720020 TextButtonClass::SetText(wchar_t const *, bool) (?)
void TextButtonClass::SetText(WideChar const * text, bool resize)
{
	Text = text;  // +0x38
	MarkRedraw(); // slot 18
	if (resize && Text != nullptr) {
		// Drawing::GetFont gets the style in ECX and does not read it.
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0
		Width = font->GetTextWidth(Text, 0) + 8;    // 0x433ED0
		Height = font->LineHeight + 2;
	}
}

// gamemd 0x720200 TextButtonClass::SetStyle(TextPrintType) (?)
void TextButtonClass::SetStyle(unsigned style)
{
	Style = style; // +0x3C
}

// gamemd 0x720070 TextButtonClass::DrawBackground() (?)
void TextButtonClass::DrawBackground()
{
	if (Bare) { // +0x35
		return;
	}
	if (Outlined) { // +0x34
		ColorScheme const * const scheme = ColorScheme::Array.Items[GetColorScheme()]; // 0x4E12D0, unchecked
		ConvertClass const * const convert = scheme->LightConvert;                    // +0x30C
		unsigned const color = convert->BytesPerPixel == 1                             // +0x04
			? static_cast<unsigned char const *>(convert->PaletteData)[12]             // +0x174
			: static_cast<unsigned short const *>(convert->PaletteData)[12];
		// Quirk kept: the far corner goes where the size belongs.
		RectangleStruct const outline{X - 1, Y - 1, X + Width + 2, Y + Height + 2};
		DSurface::Temp->DrawRect(&outline, color); // 0x887314, slot 22
	}
	int const style = Disabled ? 3 : (IsPressed ? 0 : 1); // +0x1E, +0x2C
	RectangleStruct const box{X, Y, Width, Height};
	Draw_Box(&box, style, true); // 0x4A5A50
}

// gamemd 0x720140 TextButtonClass::DrawText(wchar_t const *) (?)
void TextButtonClass::DrawText(WideChar const * text)
{
	int index = GetColorScheme(); // 0x4E12D0, asked before the text is looked at
	if (Text == nullptr) {        // +0x38: the button's own, not `text`
		return;
	}
	unsigned state;
	if (Disabled) {
		state = 0;
	} else if (IsPressed || IsOn) { // +0x2C, +0x2D
		state = 0x6000;
	} else {
		state = 0x5000;
	}
	int const count = ColorScheme::Array.Count; // 0xB054E0
	if (count == 0) {
		return;
	}
	if (index < 1 || index >= count) {
		index = 0;
	}
	ColorScheme * const scheme = ColorScheme::Array.Items[index]; // 0xB054D4
	if (scheme == nullptr) {
		return;
	}
	Point2D const position{(Width >> 1) - 1 + X, Y + 1};
	unsigned const style = Style | state | 0x100;
	RectangleStruct whole;
	DSurface::Temp->GetRect(&whole); // slot 30
	Point2D result;
	Simple_Text_Print_Wide_Scheme(&result, text, DSurface::Temp, &whole, &position, scheme, nullptr, style,
		true); // 0x4A6010
}
