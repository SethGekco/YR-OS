#pragma once

#include "ui/toggleclass.h"

// A sidebar button drawn from a shape file, flashing when asked to. Names
// from YRpp's ShapeButtonClass.h; only the members the converted methods
// touch are declared. Converted from gamemd 0x69DFF0 / 0x69E050 / 0x69E060 /
// 0x69DEA0 / 0x69DFC0 / 0x69E010 / 0x6CFCC0 / 0x6CFD40.
class ShapeButtonClass : public ToggleClass
{
public:
	// The number of command buttons the game keeps, and their names in
	// the order FindIndex answers (the table at 0x8427D0).
	static int const ButtonCount = 11;
	static char const * const ButtonNames[ButtonCount];

	// (?) The 25 button objects at 0xB0C1C0 (0x60 bytes each) and, at
	// 0xB0CB78, the slot each command button index maps to. Named by
	// behavior; YRpp names only the two functions over them.
	static ShapeButtonClass Buttons[25];
	static int ButtonSlots[ButtonCount];

	// The index of `name` in ButtonNames (exact match), -1 when absent.
	static int FindIndex(char const * name);

	// The button object of command button `index`, null when its slot is
	// outside 0..24. The index itself is not checked.
	static ShapeButtonClass * GetButton(int index);

	// Starts a flash cycle of `delay` frames with `initialDelay` extra
	// frames before the first flip, the shape shown flashed when `start`;
	// false (nothing changed) while one is running.
	bool StartFlashing(int delay, int initialDelay, bool start);

	// Stops a running flash; false when none was.
	bool StopFlashing();

	// One frame of flashing: counts down and flips IsToFlash at zero; a
	// disabled button stops flashing instead. True when something flipped
	// or stopped.
	bool AI();

	bool IsFlashing() const;

	// (?) IsToFlash as a function (YRpp lists but does not name 0x69E060);
	// named by behavior.
	bool ToFlash() const;

	// (?) Sets IsShapeLoaded; YRpp names the function, not its effect.
	void SetLoadedStatus(bool loaded);

	bool IsToFlash;       // +0x34
	int FlashDelay;       // +0x38 frames between flips; 0 when not flashing
	int FlashCounter;     // +0x3C
	bool IsShapeLoaded;   // +0x5C
};
