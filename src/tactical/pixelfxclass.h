#pragma once

// (?) A glint on a cell (YRpp names the class only, as CellClass::PixelFX):
// a colour that runs from a base colour to a peak and back while its
// phase goes from 0 to 0x2000, at a point near the cell's middle, after a
// wait. TacticalClass::DrawPixelEffects makes one for each cell that
// shows them and draws it as one pixel. 0x3C bytes; the vtable 0x7EFDA4
// has one slot, the deleting destructor (0x631F40, the compiler's). Named
// by behavior; converted from gamemd 0x631D40 / 0x631E10 / 0x631E30 /
// 0x631E50 / 0x631EE0.
class PixelFXClass
{
public:
	// (?) The two kinds' colours and timing, the table at 0x8367C8 (0x28
	// bytes each): kind 0 (water) and kind 1 (ore). Named by behavior.
	struct Kind
	{
		int Peak[3];      // +0x00  red, green, blue
		int Base[3];      // +0x0C
		int PeakJitter;   // +0x18  bits of rand each peak component loses
		int WaitMask;     // +0x1C
		int RateMax;      // +0x20
		int RateMin;      // +0x24
	};
	static Kind const Kinds[2];

	// (?) A glint of kind 0 (Reset(0)).
	PixelFXClass();

	// (?) A glint of `kind` (Reset).
	explicit PixelFXClass(int kind);

	// Slot 0: the compiler's deleting destructor (0x631F40: the vtable
	// put back, the object freed when bit 0 of the flags is set); the
	// plain body (0x631F30) only puts the vtable back.
	// gamemd 0x631F30 PixelFXClass::~PixelFXClass() (?)
	// gamemd 0x631F40 PixelFXClass::~PixelFXClass() (deleting) (?)
	virtual ~PixelFXClass() = default;

	// (?) Starts it anew as `kind`: from one rand, the offset (the low six
	// bits less 31 across, the next five less 15 down); the peak the
	// kind's, each component less that many low bits of a second rand
	// (taken in turn, when the kind has PeakJitter); the colour and the
	// base the kind's base, the phase 0; the rate from a third rand
	// (RateMin plus the remainder over the range), the wait the fourth
	// rand within WaitMask. Named by behavior.
	void Reset(int kind);

	// (?) Moves the phase on by Rate times `elapsed` (at most 0x2000):
	// the low twelve bits of the phase (counted back down from 0x1000 in
	// its second half) are the share of the peak in each component of the
	// colour, the rest the base's, in 4096ths. Named by behavior.
	void Update(int elapsed);

	// (?) OffsetX and OffsetY set to `x` and `y` (0x631F10, a __thiscall;
	// no caller in the executable). Named by behavior.
	void SetOffset(int x, int y);

	// (?) Counts the wait down by `elapsed`; true (the wait set to 0) once
	// it is 0 or less. Named by behavior.
	bool Wait(int elapsed);

	int Color[3] = {};      // +0x04  red, green, blue now
	int Phase = 0;          // +0x10  0 to 0x2000; the colour peaks at 0x1000
	int Rate = 0;           // +0x14  phase per millisecond
	int Peak[3] = {};       // +0x18
	int Base[3] = {};       // +0x24
	int OffsetX = 0;        // +0x30  from the tile rectangle's middle
	int OffsetY = 0;        // +0x34
	int Delay = 0;          // +0x38  milliseconds before it shows
};
