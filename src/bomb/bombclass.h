#pragma once

#include "abstract/abstractclass.h"

class HouseClass;
class ObjectClass;
class TechnoClass;

// A planted Ivan bomb (YRpp BombClass.h). Only the members the converted
// functions touch are declared, with their original offsets (the
// AbstractClass base takes the first 0x24 bytes; the AudioController at
// +0x3C is a later conversion).
class BombClass : public AbstractClass
{
public:
	// gamemd 0x4393E0 BombClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bomb; }

	// The DeathBomb flag (a BOOL in the executable).
	bool IsDeathBomb() const;

	// Whether the bomb is past its detonation frame and still armed; a
	// death bomb never is by this test.
	bool TimeToExplode() const;

	// The frame of the ticking-bomb icon to draw, 0..11: two frames per
	// sixth of IvanTimedDelay since planting, the odd one while the flicker
	// is on; 12 for a death bomb.
	int GetCurrentFlickerFrame() const;

	TechnoClass * Owner = nullptr;      // +0x24  who planted it
	HouseClass * OwnerHouse = nullptr;  // +0x28
	ObjectClass * Target = nullptr;     // +0x2C  what it is attached to
	int DeathBomb = 0;                  // +0x30  BOOL
	int PlantingFrame = 0;              // +0x34
	int DetonationFrame = 0;            // +0x38
	int TickSound = 0;                  // +0x50
	int ShouldPlayTickingSound = 0;     // +0x54  BOOL
	bool Harmless = false;              // +0x58  set once detonated or removed
};
