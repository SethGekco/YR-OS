#pragma once

#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AnimClass;
class BuildingTypeClass;
class InfantryClass;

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
// followed by the building state, 0x720 bytes in all. Only the fields the
// converted functions touch are declared, with their original offsets. The
// vtable (0x7E3EBC, 322 slots) adds 13 to TechnoClass's 309 (MERGE:
// BuildingClass vtable and fields). A slot whose body is not converted is
// pure here (docs/PLAN.md, wave 4a).
class BuildingClass : public TechnoClass
{
public:
	// 0x459EC0: mov eax, 6.
	AbstractType WhatAmI() const override { return AbstractType::Building; }

	// Slot 32 (+0x80). 0x457620 is vtable-only: a jump into the type's
	// IsVehicle.
	bool IsStrange() const override;

	// Slot 34 (+0x88). 0x459EE0 is vtable-only: mov eax, [ecx+0x520].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). 0x459ED0 is vtable-only: the type's UIName.
	WideChar const * GetUIName() const override;

	// Slot 37 (+0x94): some health left, a ClickRepairable type, not a
	// deployed vehicle, and TechnoClass's test.
	bool CanBeRepaired() const override;

	// Slot 43 (+0xAC). 0x459EF0 is vtable-only: Location less half a cell
	// in X and Y.
	CoordStruct * GetRenderCoords(CoordStruct * result) const override;

	// Slot 128 (+0x200). 0x454250 is vtable-only: IsReadyToCommence.
	bool ReadyToNextMission() const override { return IsReadyToCommence; }

	// Slot 254 (+0x3F8). Pure: BuildingClass's body (0x4526F0, vtable-only,
	// the occupants' weapons) is not written.
	WeaponStruct * GetWeapon(int index) override = 0;

	// Slot 258 (+0x408). 0x4581F0 is vtable-only: mov eax, [ecx+0x694].
	int GetOccupantCount() const override { return Occupants.Count; }

	// Slot 288 (+0x480). Pure: BuildingClass's body (0x455D50) needs
	// IsUnitFactory's type flags, not named yet.
	void SetDestination(AbstractClass * destination, bool unknown) override = 0;

	// Deletes the animation in a slot (All: every slot) and clears it.
	void DestroyNthAnim(BuildingAnimSlot slot);

	// When the building is warped out by a temporal weapon: power off and
	// every animation paused at its frame.
	void DisableTemporal();
	// When it comes back: power on and the animations resume.
	void EnableTemporal();

	// The power this building draws: the type's Drain, plus ExtraPowerDrain
	// when flagged, plus the upgrades' Drain when upgraded; nothing while
	// unpowered or being warped out.
	int GetPowerDrain() const;

	BuildingTypeClass * Type = nullptr;    // +0x520
	AnimClass * Anims[21] = {};            // +0x55C  one per BuildingAnimSlot
	BuildingTypeClass * Upgrades[3] = {};  // +0x5EC
	bool HasPower = false;                 // +0x660
	bool HasExtraPowerDrain = false;       // +0x669
	DynamicVectorClass<InfantryClass *> Occupants; // +0x684  garrisoned infantry
	bool IsReadyToCommence = false;        // +0x6DD
	unsigned char UpgradeLevel = 0;        // +0x702  how many upgrades are placed
};
