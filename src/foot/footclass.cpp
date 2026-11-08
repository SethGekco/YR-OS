#include "foot/footclass.h"

// gamemd 0x4DF0D0 FootClass::AbortMotion()
void FootClass::AbortMotion()
{
	unknown_5A0 = nullptr;
	Destination = nullptr;
}

// gamemd 0x4DA1C0 FootClass::ClearNavigationList()
void FootClass::ClearNavigationList()
{
	NavQueue.Clear(); // through the vector's vtable (slot 3)
}
