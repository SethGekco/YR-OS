#pragma once

#include "core/basicstructures.h"
#include "ui/controlclass.h"

// Which characters an edit box takes (YRpp EditFlag); bits of
// EditClass::EditFlags.
enum class EditFlag : unsigned
{
	Alpha = 0x1,   // letters
	Digit = 0x2,   // digits
	Other = 0x4,   // anything that is neither
	ToUpper = 0x8, // letters made upper case first
};

// A one-line text box the keyboard types into (YRpp EditClass.h; vtable
// 0x7E81A4, 39 slots: ControlClass's 34, three of them its own, and five
// new; 0x48 bytes). The text is the caller's buffer, not owned. Wave 14b,
// lower range.
class EditClass : public ControlClass
{
public:
	// A control of `id` answering left presses, not sticky, at (x, y);
	// `text` in a buffer of `maxLength` characters (the terminator
	// included: MaxLength keeps one less), `textFlags` the print style
	// without its centring bit (0x100), `editFlags` the characters it
	// takes, the gadgets' colour scheme; redrawn. A height of -1 is the
	// font's line height plus one; a width of -1 the text's width plus 6,
	// or, for an empty text, the width of "X" for every character plus 2.
	EditClass(unsigned id, WideChar * text, int maxLength, unsigned textFlags, int x, int y, int width, int height,
		unsigned editFlags);
	// Gives up the keyboard focus (GadgetClass's, not through the table)
	// when it has it, then GadgetClass's destructor.
	~EditClass() override;

	// Slot 20 (+0x50): the length counted again (0 without a text), then
	// GadgetClass's.
	void SetFocus() override;
	// Slot 27 (+0x6C): when ControlClass's Draw says so, with the cursor
	// hidden over the box (WWMouseClass slot 8), the background (slot 36)
	// and the text (slot 37); the cursor shown again (slot 9).
	bool Draw(bool forced) override;
	// Slot 31 (+0x7C): nothing (false) while IsReadOnly. A left press
	// takes the focus (slot 20) and a redraw. A key while focused: Escape
	// (0x1B) lets go of the focus (slot 21) and answers ControlClass's
	// Action with no events; else the key is turned into a character
	// (the input manager's To_ASCII, 0x54F450): a digit from the
	// virtual-key bit (0x1000) loses that bit, a printable character (no
	// virtual-key bit, 0x20 to 0xFF), Return (0x0D) or Backspace (8) is
	// typed (slot 38) unless a left or right release (0x44) came with it;
	// what is typed and accepted, and any other key, is swallowed (the
	// key and the keyboard event cleared). Then ControlClass's Action
	// with what is left (modifier none).
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// Slot 34 (+0x88): shows `text` (a buffer of `maxLength` characters,
	// the terminator included) and redraws.
	virtual void SetText(WideChar * text, int maxLength);
	// Slot 35 (+0x8C).
	virtual WideChar * GetText();
	// Slot 36 (+0x90): a box of style 4, filled, over the gadget.
	virtual void DrawBackground();
	// Slot 37 (+0x94): `text` one pixel inside the box (DSurface::Temp,
	// the scheme of Color, cut to the width less 2), and while focused a
	// cursor ("_") after it when there is room for another character.
	virtual void DrawText(WideChar const * text);
	// Slot 38 (+0x98): types `character`; false only for Return (0x0D),
	// which lets go of the focus. 0 does nothing; Backspace (8) takes the
	// last character off. Another character is added (and a redraw) when
	// it fits in the width less 2 and in MaxLength, is printable (a space
	// not first) and is one EditFlags takes (a space always), made upper
	// case first with EditFlag::ToUpper; true whether or not.
	virtual bool HandleKeyInput(int character);

	unsigned TextFlags = 0; // +0x2C  YRpp TextPrintType
	unsigned EditFlags = 0; // +0x30  EditFlag bits
	WideChar * Text = nullptr; // +0x34
	int MaxLength = 0;      // +0x38  characters the buffer holds, the terminator not counted
	int Length = 0;         // +0x3C
	int Color = 0;          // +0x40  the index of the scheme in ColorScheme::Array
	int IsReadOnly = 0;     // +0x44  YRpp: bool; the code writes and tests it as a dword
};
