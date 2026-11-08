#include "bomb/bombclass.h"

#include "game/globals.h"

// gamemd 0x4389F0 BombClass::IsDeathBomb() const
bool BombClass::IsDeathBomb() const
{
	// The executable returns the BOOL itself; a caller tests it for zero.
	return DeathBomb != 0;
}

// gamemd 0x438A70 BombClass::TimeToExplode() const
bool BombClass::TimeToExplode() const
{
	// The detonation frame must lie strictly before the current one.
	if (DeathBomb == 0 && DetonationFrame < Unsorted::CurrentFrame) {
		return !Harmless;
	}
	return false;
}
