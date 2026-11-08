#pragma once

#include "techno/technoclass.h"

class AnimClass;
class BuildingTypeClass;

// The animation slots of a building (YRpp BuildingAnimSlot), indexes of
// BuildingClass::Anims.
enum class BuildingAnimSlot : int
{
	All = -2,
	None = -1,
	Upgrade1 = 0,
	Upgrade2 = 1,
	Upgrade3 = 2,
	Active = 3,
	ActiveTwo = 4,
	ActiveThree = 5,
	ActiveFour = 6,
	PreProduction = 7,
	Production = 8,
	Turret = 9,
	Special = 10,
	SpecialTwo = 11,
	SpecialThree = 12,
	SpecialFour = 13,
	Super = 14,
	SuperTwo = 15,
	SuperThree = 16,
	SuperFour = 17,
	Idle = 18,
	LowPower = 19,
	SuperLowPower = 20,
	Count = 21,
};

// A placed building (YRpp BuildingClass.h): a TechnoClass (0x520 bytes)
// followed by the building state. Only the fields the converted functions
// touch are declared, with their original offsets. MERGE: TechnoClass's
// base chain (ObjectClass → MissionClass → RadioClass) belongs to the
// 0x500000-0x7c8361 conversion, so a BuildingClass is not yet an
// ObjectClass here; its TechnoClass virtuals stay pure.
class BuildingClass : public TechnoClass
{
public:
	// Deletes the animation in a slot (All: every slot) and clears it.
	void DestroyNthAnim(BuildingAnimSlot slot);

	// When the building is warped out by a temporal weapon: power off and
	// every animation paused at its frame.
	void DisableTemporal();
	// When it comes back: power on and the animations resume.
	void EnableTemporal();

	BuildingTypeClass * Type = nullptr; // +0x520
	AnimClass * Anims[21] = {};         // +0x55C  one per BuildingAnimSlot
	bool HasPower = false;              // +0x660
};
