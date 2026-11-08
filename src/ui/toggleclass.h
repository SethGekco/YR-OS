#pragma once

#include "ui/gadgetclass.h"

// A two-state button. Names from YRpp's ToggleClass.h; converted from
// the functions at 0x723EA0 / 0x723EB0. The ControlClass between GadgetClass
// and ToggleClass is not modelled yet (MERGE: ControlClass).
class ToggleClass : public GadgetClass
{
public:
	void TurnOn();
	void TurnOff();

	bool IsPressed;  // +0x2C
	bool IsOn;       // +0x2D
};
