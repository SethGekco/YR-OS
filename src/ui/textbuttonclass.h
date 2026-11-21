#pragma once

#include "core/basicstructures.h"
#include "ui/toggleclass.h"

// (?) A toggle button drawn as a box with a line of text centred in it
// (RTTI name TextButtonClass, vtable 0x7F55DC: ToggleClass's 34 slots and
// four of its own; 0x40 bytes). Not in YRpp; the members are named by
// behavior. Nothing in the executable calls either constructor (0x71FF20,
// 0x71FFB0, not ledger functions); converted in wave 19b (upper range)
// because its slots are on the frontier. The drawing goes to
// DSurface::Temp (0x887314).
class TextButtonClass : public ToggleClass
{
public:
	// The constructor at 0x71FFB0 (not a ledger function): ToggleClass's
	// (id 0, an empty rectangle), no text, style 2, no outline; the word
	// at +0x35 is not stored (false here).
	TextButtonClass();

	// The constructor at 0x71FF20 (not a ledger function): ToggleClass's
	// with `id` and the rectangle, showing `text` (the pointer is kept, not
	// a copy) in `style`, with the outline flag `outlined` (+0x34) and
	// `bare` (+0x35). A width of -1 is the text's width (the font's,
	// Drawing::GetFont: GetTextWidth with no limit) plus 8, a height of -1
	// the font's LineHeight plus 2.
	TextButtonClass(unsigned id, WideChar const * text, unsigned style, int x, int y, int width = -1, int height = -1,
		bool outlined = false, bool bare = false);

	// Slot 0: nothing of its own; GadgetClass's destructor (the deleting
	// form calls it directly).
	~TextButtonClass() override;

	// Slot 27 (+0x6C): when ControlClass's Draw says so, the box (slot 36)
	// and the text over it (slot 37, handed the button's text); answers
	// whether it drew.
	bool Draw(bool forced) override;

	// (?) Slot 34 (+0x88): the text from now on (the pointer kept, not a
	// copy; null for none) and a redraw (slot 18). With `resize` and a
	// text, the button takes the text's width plus 8 and the font's
	// LineHeight plus 2. Named by behavior.
	virtual void SetText(WideChar const * text, bool resize);

	// (?) Slot 35 (+0x8C): the text style from now on. Named by behavior.
	virtual void SetStyle(unsigned style);

	// (?) Slot 36 (+0x90): nothing for a bare button (+0x35). Otherwise,
	// when outlined (+0x34), DSurface::Temp's DrawRect (slot 22) in the
	// pixel of palette entry 12 of the gadgets' colour scheme
	// (ColorScheme::Array at GadgetClass::GetColorScheme, unchecked; its
	// LightConvert's byte or word table by its bytes per pixel) around
	// (X - 1, Y - 1, X + Width + 2, Y + Height + 2) - quirk kept: the far
	// corner is handed as the size, so the outline reaches X + 1 + Width
	// past the button's right edge; then Draw_Box over the button's
	// rectangle, filled, style 3 when disabled, else 0 while pressed and
	// 1 when not. Named by behavior.
	virtual void DrawBackground();

	// (?) Slot 37 (+0x94): `text` (Draw hands it the button's own) drawn on
	// DSurface::Temp, clipped to its whole rectangle, through
	// Simple_Text_Print_Wide_Scheme with the colour scheme at
	// GadgetClass::GetColorScheme's index held to the array (an index
	// below 1 or past the end is 0; nothing without schemes or for a null
	// entry), no background scheme and the last flag set. The point is
	// (X + Width / 2 - 1, Y + 1) (the half an arithmetic shift), the style
	// the button's with 0x100 (centred) and 0x5000 added, or 0x6000 while
	// pressed or on, or nothing more when disabled. Nothing while the
	// button has no text of its own (whatever `text` is). Named by
	// behavior.
	virtual void DrawText(WideChar const * text);

	bool Outlined = false;          // +0x34  (?) draw the outline
	bool Bare = false;              // +0x35  (?) no box at all
	WideChar const * Text = nullptr; // +0x38  (?) the text shown (not owned)
	unsigned Style = 2;             // +0x3C  (?) TextPrintType bits
};
