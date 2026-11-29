#include "map/gscreenclass.h"

// gamemd 0x4F4220 GScreenClass::GScreenClass()
GScreenClass::GScreenClass()
{
	ScreenShakeX = 0;   // +0x04
	ScreenShakeY = 0;   // +0x08
	RedrawBitfield = 2; // +0x0C
	// Then the vtable (0x7EA6FC).
}

// gamemd 0x4F4C00 GScreenClass::~GScreenClass() (deleting)
GScreenClass::~GScreenClass()
{
	// The deleting form stores the vtable (0x7EA6FC) and frees the object
	// (0x7C8B3D) for bit 0 of its flag: `delete` of a GScreenClass here.
	// No field is touched.
}
