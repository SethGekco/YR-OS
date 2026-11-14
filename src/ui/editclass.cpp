#include "ui/editclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ui/inputmanagerclass.h"
#include "ui/tabbedtextprint.h"
#include "ui/wwmouseclass.h"

#include <string>

namespace {

// wcslen (0x7CA405, ledger/library.tsv) on the game's 16-bit characters.
int Wide_Length(WideChar const * text)
{
	return static_cast<int>(std::char_traits<WideChar>::length(text));
}

// The C runtime's character classes (isalpha 0x7C990E, isdigit 0x7C998C,
// isalnum 0x7C9A31, isgraph 0x7C9A8D, ledger/library.tsv) in the "C"
// locale the game keeps: a look-up in the runtime's table of 257 entries
// (-1 to 255) without a range check. A character outside 0 to 255 reads
// other data of the runtime before or after the table in the original;
// here it has no class (memory-unsafe behavior replaced by a defined
// answer).
bool Is_Alpha(int c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool Is_Digit(int c)
{
	return c >= '0' && c <= '9';
}

bool Is_Alnum(int c)
{
	return Is_Alpha(c) || Is_Digit(c);
}

bool Is_Graph(int c)
{
	return c > ' ' && c < 0x7F;
}

// toupper (0x7C97D3) in the "C" locale: the ASCII fast path, any other
// value unchanged.
int To_Upper(int c)
{
	return c >= 'a' && c <= 'z' ? c - 0x20 : c;
}

// The wide strings at 0x820768 (L"X", the width of one character of an
// empty box) and 0x82076C (L"_", the cursor).
WideChar const WidthSample[] = u"X";
WideChar const Cursor[] = u"_";

} // namespace

// gamemd 0x4C2FC0 EditClass::EditClass(int, wchar_t*, int, TextPrintType, int, int, int, int, EditFlag)
EditClass::EditClass(unsigned id, WideChar * text, int maxLength, unsigned textFlags, int x, int y, int width,
	int height, unsigned editFlags)
	: ControlClass(id, x, y, width, height, static_cast<unsigned>(GadgetFlag::LeftPress), false) // 0x48E520
{
	TextFlags = textFlags & ~0x100u; // +0x2C
	EditFlags = editFlags;           // +0x30
	Text = text;                     // +0x34
	MaxLength = maxLength - 1;       // +0x38
	Length = Wide_Length(Text);      // +0x3C  (0x7CA405; the text must not be null)
	MarkRedraw();                    // slot 18
	Color = GetColorScheme();        // 0x4E12D0, +0x40
	if (width == -1 || height == -1) {
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0
		if (height == -1) {
			Height = font->LineHeight + 1; // +0x1C
		}
		if (width == -1) {
			if (Wide_Length(Text) != 0) {
				Width = font->GetTextWidth(Text, 0) + 6; // 0x433ED0
			} else {
				Width = font->GetTextWidth(WidthSample, 0) * (MaxLength + 1) + 2;
			}
		}
	}
	IsReadOnly = 0; // +0x44
}

// gamemd 0x4C30B0 EditClass::~EditClass()
// gamemd 0x4B57D0 EditClass::~EditClass() (deleting)
EditClass::~EditClass()
{
	// GadgetClass's own two, called directly (a drop list's KillFocus,
	// which only folds the list up, is not reached from here).
	if (GadgetClass::IsFocused()) {   // 0x4E19F0
		GadgetClass::KillFocus();     // 0x4E19D0
	}
	// Then GadgetClass's destructor (0x4E1390) through the base chain.
}

// gamemd 0x4C3570 EditClass::SetFocus()
void EditClass::SetFocus()
{
	Length = 0;
	if (Text != nullptr) {
		Length = Wide_Length(Text);
	}
	GadgetClass::SetFocus(); // 0x4E19A0
}

// gamemd 0x4C3110 EditClass::Draw(bool)
bool EditClass::Draw(bool forced)
{
	if (!ControlClass::Draw(forced)) { // 0x48E620
		return false;
	}
	WWMouseClass::Instance->func_20({X, Y, Width, Height}); // 0x887640, slot 8
	DrawBackground();  // slot 36
	DrawText(Text);    // slot 37
	WWMouseClass::Instance->CallFunc10(); // slot 9
	return true;
}

// gamemd 0x4C3190 EditClass::Action(unsigned int, unsigned int *, KeyModifier)
bool EditClass::Action(unsigned flags, unsigned * key, KeyModifier)
{
	if (IsReadOnly != 0) {
		return false;
	}
	unsigned const leftPress = static_cast<unsigned>(GadgetFlag::LeftPress);
	unsigned const keyboard = static_cast<unsigned>(GadgetFlag::Keyboard);
	unsigned const releases = static_cast<unsigned>(GadgetFlag::LeftRelease) | static_cast<unsigned>(GadgetFlag::RightRelease);
	if ((flags & leftPress) != 0) {
		flags &= ~leftPress;
		SetFocus();   // slot 20
		MarkRedraw(); // slot 18
	}
	if ((flags & keyboard) != 0 && IsFocused()) { // slot 22
		if (*key == 0x1B) {
			KillFocus(); // slot 21
			return ControlClass::Action(0, key, KeyModifier::None); // 0x48E5A0
		}
		// The key's character (the input manager at 0x87F770, unchecked).
		unsigned const ascii = InputManagerClass::Instance->To_ASCII(static_cast<unsigned short>(*key)); // 0x54F450, low byte
		unsigned const pressed = *key;
		bool swallow = true;
		if ((pressed & 0x1000) != 0 && ascii >= '0' && ascii <= '9') {
			// A digit from the virtual-key bit (the numeric keypad): the
			// bit is taken off the key whatever happens next.
			*key = pressed & ~0x1000u;
			if ((flags & releases) != 0) {
				return ControlClass::Action(flags, key, KeyModifier::None);
			}
			swallow = HandleKeyInput(static_cast<int>(ascii)); // slot 38
		} else if (((pressed & 0x1000) == 0 && ascii >= 0x20) || pressed == 0x0D || pressed == 8) {
			if ((flags & releases) != 0) {
				return ControlClass::Action(flags, key, KeyModifier::None);
			}
			// Quirk kept: the character is asked for again, and this time
			// taken as a signed byte (one of 0x80 to 0xFF goes in negative).
			signed char const again = static_cast<signed char>(
				InputManagerClass::Instance->To_ASCII(static_cast<unsigned short>(pressed))); // 0x54F450
			swallow = HandleKeyInput(again); // slot 38
		}
		// Any other key (no character, or a virtual key that is not a
		// digit) is swallowed as well.
		if (swallow) {
			flags &= ~keyboard;
			*key = 0;
		}
	}
	return ControlClass::Action(flags, key, KeyModifier::None); // 0x48E5A0
}

// gamemd 0x4C30E0 EditClass::SetText(wchar_t*, int)
void EditClass::SetText(WideChar * text, int maxLength)
{
	Text = text;
	MaxLength = maxLength - 1;
	Length = Wide_Length(text); // the text must not be null
	MarkRedraw(); // slot 18
}

// gamemd 0x4B55A0 EditClass::GetText()
WideChar * EditClass::GetText()
{
	return Text;
}

// gamemd 0x4C32A0 EditClass::DrawBackground()
void EditClass::DrawBackground()
{
	RectangleStruct const box{X, Y, Width, Height};
	Draw_Box(&box, 4, true); // 0x4A5A50
}

// gamemd 0x4C32E0 EditClass::DrawText(wchar_t*)
void EditClass::DrawText(WideChar const * text)
{
	// Style bit 0x2000 marks a focused box (the printers do not read it).
	unsigned const focusBit = IsFocused() ? 0x2000u : 0u; // slot 22
	ColorScheme * const scheme = ColorScheme::Array.Items[Color]; // 0xB054D4
	Point2D position{X + 1, Y + 1};
	Point2D result;
	RectangleStruct whole;
	Tabbed_Text_Print_Wide(&result, text, DSurface::Temp, DSurface::Temp->GetRect(&whole), &position, scheme, 0,
		TextFlags | focusBit, static_cast<unsigned>(Width - 2), nullptr); // 0x887314, slot 30; 0x4A6500
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	if (!IsFocused()) { // slot 22, asked again
		return;
	}
	if (static_cast<unsigned>(Wide_Length(text)) >= static_cast<unsigned>(MaxLength)) {
		return;
	}
	if (font->GetTextWidth(text, 0) + font->GetTextWidth(Cursor, 0) >= Width - 2) { // 0x433ED0
		return;
	}
	// The cursor after the text, its width unlimited (-1).
	position = Point2D{font->GetTextWidth(text, 0) + 1 + X, Y + 1};
	Tabbed_Text_Print_Wide(&result, Cursor, DSurface::Temp, DSurface::Temp->GetRect(&whole), &position,
		ColorScheme::Array.Items[Color], 0, TextFlags | focusBit, 0xFFFFFFFFu, nullptr);
}

// gamemd 0x4C3420 EditClass::HandleKeyInput(int)
bool EditClass::HandleKeyInput(int character)
{
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	if (character == 0) {
		return true;
	}
	if (character == 8) {
		if (Length != 0) {
			--Length;
			Text[Length] = 0;
			MarkRedraw(); // slot 18
		}
		return true;
	}
	if (character == 0x0D) {
		KillFocus(); // slot 21
		return false;
	}
	// The character's width is asked of its 16 low bits (0x4349B0).
	if (font->GetTextWidth(Text, 0) + font->GetCharacterWidth(static_cast<WideChar>(character)) >= Width - 2) {
		return true;
	}
	if (static_cast<unsigned>(Length) >= static_cast<unsigned>(MaxLength)) {
		return true;
	}
	// Printable, or a space that is not the first character.
	if (!Is_Graph(character)) {
		if (character != ' ' || Length == 0) {
			return true;
		}
	}
	if ((EditFlags & static_cast<unsigned>(EditFlag::ToUpper)) != 0 && Is_Alpha(character)) {
		character = To_Upper(character);
	}
	bool const taken = ((EditFlags & static_cast<unsigned>(EditFlag::Digit)) != 0 && Is_Digit(character))
		|| ((EditFlags & static_cast<unsigned>(EditFlag::Alpha)) != 0 && Is_Alpha(character))
		|| ((EditFlags & static_cast<unsigned>(EditFlag::Other)) != 0 && !Is_Alnum(character))
		|| character == ' ';
	if (!taken) {
		return true;
	}
	Text[Length] = static_cast<WideChar>(character);
	++Length;
	Text[Length] = 0;
	MarkRedraw(); // slot 18
	return true;
}
