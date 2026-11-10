#pragma once

#include "abstract/abstractclass.h"
#include "audio/audiocontroller.h"

class HouseClass;
class ObjectClass;
class TechnoClass;

// A planted Ivan bomb (YRpp BombClass.h). Only the members the converted
// functions touch are declared, with their original offsets (the
// AbstractClass base takes the first 0x24 bytes).
class BombClass : public AbstractClass
{
public:
	// gamemd 0x4393E0 BombClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bomb; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x5C).
	// gamemd 0x4393D0 BombClass::Size() const
	int Size() const override { return 0x5C; }

	// Slot 13 (+0x34): the base's values, the ids of the owning house, the
	// planter and the target (in that order, each only when set), then
	// the Harmless flag.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// The DeathBomb flag (a BOOL in the executable).
	bool IsDeathBomb() const;

	// Whether the bomb is past its detonation frame and still armed; a
	// death bomb never is by this test.
	bool TimeToExplode() const;

	// The frame of the ticking-bomb icon to draw, 0..11: two frames per
	// sixth of IvanTimedDelay since planting, the odd one while the flicker
	// is on; 12 for a death bomb.
	int GetCurrentFlickerFrame() const;

	// Takes the bomb off its target (the target forgets it and its
	// BombVisible) and makes it harmless: no owner, no house, no target,
	// the ticking sound ended (fading out) and not to be played again.
	void Disarm();

	TechnoClass * Owner = nullptr;      // +0x24  who planted it
	HouseClass * OwnerHouse = nullptr;  // +0x28
	ObjectClass * Target = nullptr;     // +0x2C  what it is attached to
	int DeathBomb = 0;                  // +0x30  BOOL
	int PlantingFrame = 0;              // +0x34
	int DetonationFrame = 0;            // +0x38
	AudioController Audio;              // +0x3C  the ticking sound
	int TickSound = 0;                  // +0x50
	int ShouldPlayTickingSound = 0;     // +0x54  BOOL
	bool Harmless = false;              // +0x58  set once detonated or removed
};
