#pragma once

#include "ui/controlclass.h"

struct RectangleStruct;

// A bar showing a value from 0 to a maximum, with a thumb to drag it (YRpp
// GaugeClass.h; vtable 0x7E9384, 42 slots: ControlClass's 34 and eight of
// its own). Wave 13a, surface pass.
class GaugeClass : public ControlClass
{
public:
	// A control of `id` at the rectangle reacting to left press, held and
	// release (7), sticky; a maximum of 255 (a redraw asked when that
	// changes, through GaugeClass's own slot 18), the value set to 0
	// (clamped: a negative maximum gives the maximum), a thumb, colourised,
	// horizontal when wider than high, no click offset.
	GaugeClass(unsigned id, int x, int y, int width, int height);

	// The loading path and the tests (as ControlClass has).
	GaugeClass() = default;
	// (?) ControlClass's copy, then the gauge's flags, maximum, value and
	// click offset. YRpp calls 0x5581A0 SliderClass's copy constructor;
	// the body stores GaugeClass's vtable and copies only the gauge.
	GaugeClass(GaugeClass & other);

	// Slot 0: nothing of its own; the gadget's destructor.
	~GaugeClass() override;

	// Slot 27 (+0x6C): when ControlClass's Draw says so, with the cursor
	// hidden over the rectangle (slot 8 of WWMouseClass::Instance,
	// unchecked), a box of style 0 filled over the rectangle, the filled
	// part of a colourised gauge in the gadget scheme's main shade
	// (FileSystem's PALETTE_PAL pixel of entry MainShadeIndex of
	// ColorScheme::Array[GadgetClass::GetColorScheme()]) from one pixel
	// inside the edge to the value's pixel when that is not before it, the
	// thumb (slot 39) when there is one, then the cursor shown (slot 9).
	bool Draw(bool forced) override;

	// Slot 31 (+0x7C): nothing without a thumb. Otherwise the sticky
	// handling (slot 30); a press notes how far into the thumb the mouse
	// is (ClickDiff, 0 outside it) and shrinks that until the value under
	// the mouse is not below the current one; a press, or the mouse held
	// on the gauge holding it, sets the value under the mouse less the
	// offset: when it changed, ControlClass's action with the flags as
	// they came; when not, ControlClass's action with no flags and `*key`
	// cleared, true. Anything else: ControlClass's action without the held
	// bit. Quirk: ControlClass is always handed modifier 0.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// Slot 34 (+0x88): a new maximum; true and a redraw (slot 18) when it
	// changed. The value is not clamped to it.
	virtual bool SetMaximum(int value);
	// Slot 35 (+0x8C): the value clamped to 0 (first) and the maximum; true
	// and a redraw when it changed.
	virtual bool SetValue(int value);
	// Slot 36 (+0x90).
	virtual int GetValue();
	// Slot 37 (+0x94).
	virtual void SetThumb(bool value);
	// Slot 38 (+0x98): the thumb's size along the gauge, 4.
	virtual int GetThumbPixel();
	// Slot 39 (+0x9C): a box of style 1, filled, 4 pixels long at the
	// value's pixel (at most two before the maximum's when it would reach
	// past it), across the gauge. Quirk: the position is kept from before
	// the gauge's X, also for a vertical gauge.
	virtual void DrawThumb();
	// Slot 40 (+0xA0): the value at screen coordinate `pixel` (X or Y by
	// the orientation): its offset past the edge, less one, clamped to 0
	// and the length less 2, times the maximum over the length less 2,
	// truncated (x87, runtime/fpu.h).
	virtual int PixelToValue(int pixel);
	// Slot 41 (+0xA4): the screen coordinate of `value`: the edge plus
	// value over the maximum times the length less 2, truncated.
	virtual int ValueToPixel(int value);

	bool IsColorized = false; // +0x2C
	bool HasThumb = false;    // +0x2D
	bool IsHorizontal = false; // +0x2E
	int MaxValue = 0;         // +0x30
	int CurrentValue = 0;     // +0x34
	int ClickDiff = 0;        // +0x38  where in the thumb the press was
};

// A gauge whose filled part is red up to RedLimit, then yellow up to
// YellowLimit, then green (YRpp TriColorGaugeClass.h; vtable 0x7E9430, 44
// slots: GaugeClass's 42 and two of its own; the colours are entries 6, 5
// and 3 of FileSystem's PALETTE_PAL).
class TriColorGaugeClass : public GaugeClass
{
public:
	// GaugeClass's construction (the same body inline), both limits 0.
	TriColorGaugeClass(unsigned id, int x, int y, int width, int height);

	TriColorGaugeClass() = default;

	// Slot 0.
	~TriColorGaugeClass() override;

	// Slot 27: GaugeClass's Draw first (cursor, box, bar, thumb); when it
	// drew, the cursor hidden again, a box of style 1 for a disabled gauge
	// (else 0), filled, the bands (see the definition: the bands past the
	// first are placed by quirky arithmetic, kept), the thumb, the cursor.
	bool Draw(bool forced) override;

	// Slots 42 and 43 (+0xA8, +0xAC): a limit within 0 and below the
	// maximum is taken (a redraw, true); others are ignored (false).
	virtual bool SetRedLimit(int value);
	virtual bool SetYellowLimit(int value);

	int RedLimit = 0;    // +0x3C
	int YellowLimit = 0; // +0x40
};
