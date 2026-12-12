#include "map/gscreenclass.h"

// gamemd 0x4F4220 GScreenClass::GScreenClass()
GScreenClass::GScreenClass()
	: ScreenShakeX(0)   // +0x04
	, ScreenShakeY(0)   // +0x08
	, RedrawBitfield(2) // +0x0C
{
	// Then the vtable (0x7EA6FC).
}
