#include "bomb/bombclass.h"

#include "game/globals.h"
#include "rules/rulesclass.h"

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

// gamemd 0x438A00 BombClass::GetCurrentFlickerFrame() const
int BombClass::GetCurrentFlickerFrame() const
{
	// Only the value 1 counts as a death bomb here (IsDeathBomb tests for
	// non-zero).
	if (DeathBomb == 1) {
		return 12;
	}
	RulesClass const & rules = *RulesClass::Instance;
	// Integer divisions as in the original: an IvanTimedDelay below 6 or an
	// IvanIconFlickerRate of 0 divides by zero there as well.
	int frame = ((Unsorted::CurrentFrame - PlantingFrame) / (rules.IvanTimedDelay / 6)) * 2;
	if (rules.IvanIconFlickerRate <= Unsorted::CurrentFrame % (rules.IvanIconFlickerRate * 2)) {
		frame += 1;
	}
	if (frame > 11) {
		frame = 11;
	}
	return frame;
}
