#pragma once

#include "ui/toggleclass.h"

// A sidebar or menu button drawn from a shape file. Names from YRpp's
// ShapeButtonClass.h; only the flashing fields the converted method touches
// are declared. Converted from gamemd 0x69DFF0. StartFlashing (0x69DFC0)
// and AI (0x69E010) are the next conversions of this class.
class ShapeButtonClass : public ToggleClass
{
public:
	// Ends a flash in progress; returns whether one was.
	bool StopFlashing();

	bool IsToFlash;    // +0x34
	int FlashDelay;    // +0x38 frames between flips; 0 when not flashing
	int FlashCounter;  // +0x3C
};
