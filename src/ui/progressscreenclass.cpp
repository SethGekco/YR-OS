#include "ui/progressscreenclass.h"

// gamemd 0x642B10 ProgressScreenClass::SetSide(int side)
void ProgressScreenClass::SetSide(int side)
{
	PlayerSide = side;
}

// gamemd 0x642B20 ProgressScreenClass::GetSide() const
int ProgressScreenClass::GetSide() const
{
	return PlayerSide;
}
