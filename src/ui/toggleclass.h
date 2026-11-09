#pragma once

#include "ui/controlclass.h"

// A two-state button (YRpp ToggleClass.h): a ControlClass (0x2C bytes)
// with the pressed and on flags. Converted from the functions at 0x723EA0 /
// 0x723EB0 / 0x723E60.
class ToggleClass : public ControlClass
{
public:
	// A control of `id` at the rectangle, reacting to left press and
	// release (GadgetFlag 5), sticky, neither pressed nor on.
	ToggleClass(unsigned id, int x, int y, int width, int height);

	// The loading path and the tests: ControlClass has no default
	// constructor, so an empty one with id 0 and no flags.
	ToggleClass() : ControlClass(0, 0, 0, 0, 0, 0u, false) {}

	void TurnOn();
	void TurnOff();

	bool IsPressed = false;  // +0x2C
	bool IsOn = false;       // +0x2D
	int ToggleType = 0;      // +0x30  YRpp's name; the constructor zeroes it
};
