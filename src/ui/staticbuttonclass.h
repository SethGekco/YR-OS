#pragma once

#include "core/basicstructures.h"
#include "runtime/buffer.h"
#include "ui/gadgetclass.h"

// (?) A gadget showing one line of text over the screen it covers, which
// it saves on its first drawing and puts back before each new text (RTTI
// name StaticButtonClass, vtable 0x7F3EA0: GadgetClass's 33 slots and three
// of its own; 0x38 bytes). Not in YRpp; the members are named by
// behavior. Nothing in the executable calls either constructor (0x6C6540,
// 0x6C65D0, not ledger functions); the class is converted in wave 19b
// (upper range) because its slots are on the frontier. The drawing goes to
// DSurface::Temp (0x887314).
class StaticButtonClass : public GadgetClass
{
public:
	// The constructor at 0x6C65D0 (not a ledger function): an empty
	// gadget at (0, 0), no text, style 2.
	StaticButtonClass();

	// The constructor at 0x6C6540 (not a ledger function): a gadget at
	// (x, y), `width` by `height` (no flags, not sticky), in text style
	// `style`, showing `text` (SetText without resizing). A width or
	// height of -1 is the text's (the font's, Drawing::GetFont: the
	// text's width with no limit, the font's LineHeight). `id` is not
	// read.
	StaticButtonClass(unsigned id, WideChar const * text, unsigned style, int x, int y, int width = -1,
		int height = -1);

	// Slot 0: the text's block freed (the pointer is not cleared), then
	// the saved screen (Buffer's destructor) and GadgetClass's destructor.
	~StaticButtonClass() override;

	// Slot 27 (+0x6C): when GadgetClass's Draw says so, the saved screen
	// put back (slot 34) and the text drawn on it (slot 35); answers
	// whether it drew.
	bool Draw(bool forced) override;

	// (?) Slot 33 (+0x84): the text from now on, a copy (the old one
	// freed; null for none: wcslen + 1 characters from operator new, left
	// null when that fails), and a redraw (slot 18). With `resize` and a
	// text, the screen saved so far is put back first (slot 34), the
	// gadget takes the text's size (the font's: GetTextWidth with no
	// limit, LineHeight) and the saved screen is let go (assigned an
	// empty Buffer, so the next drawing saves it afresh). Named by
	// behavior.
	virtual void SetText(WideChar const * text, bool resize);

	// (?) Slot 34 (+0x88): the screen under the gadget. Without a saved
	// one and with a positive width and height, a block of that many
	// pixels (DSurface::Temp's GetBytesPerPixel each) is built in place
	// (Buffer(int), over the old Buffer without its destructor: it held
	// no block) and the gadget's rectangle of DSurface::Temp saved into it
	// (Drawing::SaveRect). Then, with a block, that rectangle of
	// DSurface::Temp is put back from it (Drawing::RestoreRect). Named by
	// behavior.
	virtual void DrawBackground();

	// (?) Slot 35 (+0x8C): `text` (Draw hands it the gadget's own) drawn
	// on DSurface::Temp, clipped to its whole rectangle, in the style's
	// colour scheme: ColorScheme::Array at GadgetClass::GetColorScheme
	// (one past the "Grey" scheme's index, as every gadget reads it), no
	// background colour, the gadget's style. The text starts at (X, Y);
	// a centred style (0x100) moves it half the width right (toward
	// zero), a right-aligned one (0x200) Width - 1 right; both can add.
	// Nothing while the gadget has no text of its own (whatever `text`
	// is). Named by behavior.
	virtual void DrawText(WideChar const * text);

	Buffer Background{nullptr, 0}; // +0x24  (?) the screen saved under the gadget
	WideChar * Text = nullptr;     // +0x30  (?) the text shown, the gadget's own copy
	unsigned Style = 2;            // +0x34  (?) TextPrintType bits
};
