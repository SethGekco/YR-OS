// Two of the map layers' empty slots (wave 23b, lower range). See
// display/displayclass.h.
#include "display/displayclass.h"

// gamemd 0x4AEBD0 DisplayClass::Draw(int)
void DisplayClass::Draw(int unknown)
{
	(void)unknown;
}

// gamemd 0x4AEBE0 DisplayClass::DraggingInProgress() const
bool DisplayClass::DraggingInProgress() const
{
	return false;
}
