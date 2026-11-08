#include "ui/shapebuttonclass.h"

// gamemd 0x69DFF0 ShapeButtonClass::StopFlashing()
bool ShapeButtonClass::StopFlashing()
{
	if (FlashDelay != 0) {
		IsToFlash = false;
		FlashCounter = 0;
		FlashDelay = 0;
		return true;
	}
	return false;
}
