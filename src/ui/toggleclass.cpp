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
