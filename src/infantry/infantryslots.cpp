#include "infantry/infantryclass.h"

#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"

// gamemd 0x521760 InfantryClass::SpawnParachuted(CoordStruct const &)
bool InfantryClass::SpawnParachuted(CoordStruct const & coords)
{
	if (!ObjectClass::SpawnParachuted(coords)) { // 0x5F5940
		return false;
	}
	// The owner is asked without a null check.
	QueueMission(Owner->IsControlledByHuman() ? Mission::Guard : Mission::Hunt, false); // +0x21C; 0x50B730; slot 122
	PlayAnim(Sequence::Paradrop, true, false); // slot 342
	return true;
}

// gamemd 0x521D30 InfantryClass::vt_entry_300(CoordStruct *, DWORD) const
CoordStruct * InfantryClass::vt_entry_300(CoordStruct * result, int weaponIndex) const
{
	// Into a buffer of its own, then copied.
	CoordStruct flh;
	*result = *GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // slot 44
	return result;
}

// gamemd 0x51F330 InfantryClass::vt_entry_428()
void InfantryClass::vt_entry_428()
{
	int const weapon = SelectWeapon(nullptr); // slot 185
	if (Target != nullptr && IsCloseEnough(Target, weapon)) { // +0x2B4; slot 234
		return;
	}
	CoordStruct here = Location; // +0x9C
	AbstractClass * const threat = GreatestThreat(1, &here, false); // slot 241
	if (Target != nullptr || threat != nullptr) {
		SetTarget(threat); // slot 242
		if (threat != nullptr) {
			return;
		}
	}
	if (CurrentMission != Mission::Guard && !GetTechnoType()->JumpJet) { // +0xAC; slot 33, +0xD94
		EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x522700 InfantryClass::DisguiseAs(AbstractClass *)
void InfantryClass::DisguiseAs(AbstractClass * target)
{
	if (target == nullptr || target->WhatAmI() != AbstractType::Infantry) { // slot 11
		return;
	}
	TechnoClass::DisguiseAs(target); // 0x70E280
	ObjectClass * const other = static_cast<ObjectClass *>(target);
	if (other->IsDisguised()) { // slot 49
		Disguise = other->GetDisguise(true);                 // slot 51; +0x518
		DisguisedAsHouse = other->GetDisguiseHouse(true);    // slot 52; +0x51C
		return;
	}
	Disguise = other->GetType();                // slot 34
	DisguisedAsHouse = other->GetOwningHouse(); // slot 15
}
