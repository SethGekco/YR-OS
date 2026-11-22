#pragma once

#include "core/basicstructures.h"
#include "ui/controlclass.h"

// (?) An eight-way dial (RTTI Dial8Class, vtable 0x7E5E3C, 0xC0 bytes;
// YRpp has no header for it): a box with a dot at each of the eight
// facings and a needle from its centre to the facing the mouse drags it
// to. Its own slots are 0 (the deleting destructor), 27 (Draw) and 31
// (Action); the rest are ControlClass's and GadgetClass's. Field and
// method names by behavior.
class Dial8Class : public ControlClass
{
public:
	// (?) gamemd 0x4A53B0 (see the .cpp; not in the ledger): a control of
	// `id` at the rectangle reacting to left press, hold and release
	// (GadgetFlag 7), sticky; the centre is the rectangle's (halves
	// rounded toward zero); the dots and the needle's ends are worked out
	// from the size; `direction` is stored and its facing is both Facing
	// and ShownFacing.
	Dial8Class(unsigned id, int x, int y, int width, int height, int direction);

	// Slot 0 (deleting 0x4A59A0): nothing of its own; GadgetClass's
	// destructor (0x4E1390) is called directly.
	~Dial8Class() override;

	// Slot 27: with the colour scheme asked first (GadgetClass::
	// GetColorScheme), nothing (false) unless ControlClass::Draw says to
	// draw. Then, with the mouse hidden (slot 3): the box (Draw_Box style
	// 0, filled), a 3 x 3 box (style 1, not filled) round each dot, and on
	// DSurface::Temp the needle (slot 12, DrawLine) from the centre to the
	// end for Facing twice: one pixel right and down in the scheme's
	// colour +0x31C, then in place in its colour +0x328 (each through
	// PALETTE_PAL). The mouse shown again (slot 4); true.
	bool Draw(bool forced) override;

	// Slot 31: StickyProcess (slot 30) first; a press (bit 0x01) sets
	// Pressed. Neither a press nor a hold (0x02) while Pressed: a release
	// (0x04) clears `*key` and Pressed, and ControlClass's action is run
	// with no events. Otherwise the direction is the mouse's position
	// (WWMouseClass slot 13) seen from the centre (Math::atan2 of the rise
	// and the run, less PI/2, times -65534/(2 PI), truncated, its 16 bits
	// rounded to 8) and its facing Facing; a facing other than ShownFacing
	// is shown (stored there) and ControlClass's action is run with
	// `flags`; the same facing clears `*key` and runs it with no events.
	// Either way true. ControlClass is always handed modifier 0.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// (?) gamemd 0x4A5950 (not in the ledger): Direction.
	int Get_Direction() const;

	// (?) gamemd 0x4A5960 (not in the ledger): `direction` stored, its
	// facing becomes Facing and ShownFacing, and a redraw is asked (slot
	// 18).
	void Set_Direction(int direction);

	// (?) Whether a press on a dial is being held (the global at 0x8A0148;
	// a dword): set by a press, cleared by a release.
	static int Pressed;

	Point2D Centre{0, 0};    // +0x2C
	Point2D Dots[8] = {};    // +0x34  north first, clockwise
	Point2D Ends[8] = {};    // +0x74  the needle's end for each facing
	int Direction = 0;       // +0xB4  a byte direction (0 north, 64 east)
	int Facing = 0;          // +0xB8  0 to 7
	int ShownFacing = 0;     // +0xBC  the facing last reported
};
