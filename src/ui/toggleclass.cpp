#include "ui/toggleclass.h"

// gamemd 0x723EA0 ToggleClass::TurnOn()
void ToggleClass::TurnOn()
{
	IsOn = true;
	MarkRedraw();
}

// gamemd 0x723EB0 ToggleClass::TurnOff()
void ToggleClass::TurnOff()
{
	IsOn = false;
	MarkRedraw();
}

// gamemd 0x723E60 ToggleClass::ToggleClass(unsigned int, int, int, int, int)
ToggleClass::ToggleClass(unsigned id, int x, int y, int width, int height)
	: ControlClass(id, x, y, width, height, 5, true)
{
	// The original stores the vtable pointer and zeroes the three fields,
	// which the member initializers do.
	IsPressed = false;
	IsOn = false;
	ToggleType = 0;
}
