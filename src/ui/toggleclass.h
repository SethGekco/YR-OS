#pragma once

#include "ui/controlclass.h"

// A two-state button (YRpp ToggleClass.h): a ControlClass (0x2C bytes)
// with the pressed and on flags. Converted from the functions at 0x723EA0 /
// 0x723EB0 / 0x723E60 / 0x723EC0.
class ToggleClass : public ControlClass
{
public:
	// A control of `id` at the rectangle, reacting to left press and
	// release (GadgetFlag 5), sticky, neither pressed nor on.
	ToggleClass(unsigned id, int x, int y, int width, int height);

	// The loading path and the tests: ControlClass has no default
	// constructor, so an empty one with id 0 and no flags.
	ToggleClass() : ControlClass(0, 0, 0, 0, 0, 0u, false) {}

	// Slot 0: nothing of its own; GadgetClass's destructor (called
	// directly by the executable's deleting form).
	~ToggleClass() override;

	void TurnOn();
	void TurnOff();

	// Slot 31: first, with no event, IsPressed follows whether the mouse
	// (WWMouseClass::Instance, unchecked) is over the button (unsigned
	// compares), a redraw asked (slot 18) when it changes; then the sticky
	// handling (slot 30). A press (0x11): pressed, a redraw, ControlClass's
	// action without the press bits, `*key` cleared; true. A release
	// (0x44) while pressed: unpressed and a redraw; over the button,
	// ToggleType 1 flips IsOn and ToggleType 2 turns it on. A release while
	// not pressed is dropped from `flags`. Then ControlClass's action.
	// Quirk: ControlClass is always handed modifier 0, whatever came in.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	bool IsPressed = false;  // +0x2C
	bool IsOn = false;       // +0x2D
	int ToggleType = 0;      // +0x30  YRpp's name; the constructor zeroes it
};
