#pragma once

#include "ui/gaugeclass.h"

class ShapeButtonClass;

// A gauge whose thumb covers a share of its length: the scroll bar of the
// list boxes (YRpp SliderClass.h; vtable 0x7ED21C, 45 slots: GaugeClass's
// 42 and three of its own). A slider of its own (not a list's) makes two
// shape buttons, plus after its right edge and minus before its left one,
// that step the value by one. Wave 14a, dialog pass.
class SliderClass : public GaugeClass
{
public:
	// GaugeClass's construction, then (unless `belongToList`) the plus
	// button (BTN-PLUS.SHP, at X + Width + 2, Y) and the minus button
	// (BTN-MINS.SHP, at X - 6, Y), each with this slider's id, peered to
	// the slider, added after it in its list and marked for redraw; a
	// thumb of one value (SetThumbSize(1) in line) and the thumb's pixels
	// worked out twice; not colourised.
	SliderClass(unsigned id, int x, int y, int width, int height, bool belongToList);
	// The loading path and the tests (as GaugeClass has).
	SliderClass() = default;

	// The assignment (DropListClass::operator= calls it for its list's
	// scroller): LinkClass's (0x556600), then every field from +0x0C to
	// +0x50 copied as it is (the gadget's, the control's, the gauge's and
	// the slider's own, the gadget pointers shared). Answers `this`.
	SliderClass & operator=(SliderClass & other);
	// Slot 0: the two buttons deleted (through their vtables), then the
	// gadget's destructor.
	~SliderClass() override;

	// Slot 19 (+0x4C): a left release on the plus button steps the value
	// up by one, on the minus button down by one (slot 44).
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo) override;
	// Slot 27 (+0x6C): a list's slider, when ControlClass's Draw says so,
	// draws a box of style 0 filled over its rectangle and the thumb (slot
	// 39), true; otherwise (also when ControlClass's Draw said no) it is
	// GaugeClass's Draw.
	bool Draw(bool forced) override;
	// Slot 31 (+0x7C): a left press before the thumb bumps the value down a
	// thumb (slot 43, true), after it up a thumb (slot 43, false); either
	// way GaugeClass's action is handed no flags; on the thumb it gets the
	// flags as they came. Then `*key` is cleared and the answer is true.
	// Other events: GaugeClass's action. Quirk: the modifier handed on is
	// always 0.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;
	// Slot 34 (+0x88): GaugeClass's; when it changed, the thumb's pixels
	// worked out again.
	bool SetMaximum(int value) override;
	// Slot 35 (+0x8C): the value is first cut to the maximum less the
	// thumb, then GaugeClass's; when it changed, the thumb's pixels.
	bool SetValue(int value) override;
	// Slot 38 (+0x98): ThumbSize.
	int GetThumbPixel() override;
	// Slot 39 (+0x9C): a box of style 1, filled, ThumbSize long at
	// ThumbStart from the gadget's edge, across the gadget.
	void DrawThumb() override;

	// Slot 42 (+0xA8): (?) the thumb's share in values: `value` cut to the
	// maximum, at least 1; a redraw (slot 18) and the thumb's pixels.
	// Named by behavior (YRpp lists only Bump and Step).
	virtual void SetThumbSize(int value);
	// Slot 43 (+0xAC): the value moved by a thumb, down for `minus`
	// (SetValue, slot 35).
	virtual bool Bump(bool minus);
	// Slot 44 (+0xB0): the value moved by one, down for `minus`.
	virtual bool Step(bool minus);

	// The thumb's size and place in pixels along the gadget: the thumb's
	// share of the maximum times the length (at least 4), and the value's
	// share times the length, at most the length less the size (x87
	// arithmetic, runtime/fpu.h).
	void RecalculateThumb();

	ShapeButtonClass * PlusGadget = nullptr;  // +0x3C  YRpp: GadgetClass *
	ShapeButtonClass * MinusGadget = nullptr; // +0x40  YRpp: GadgetClass *
	bool BelongToList = false;                // +0x44
	int Thumb = 0;                            // +0x48  the thumb's share in values
	int ThumbSize = 0;                        // +0x4C  pixels
	int ThumbStart = 0;                       // +0x50  pixels from the edge
};
