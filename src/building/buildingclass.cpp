#include "building/buildingclass.h"

#include "anim/animclass.h"

// gamemd 0x451E40 BuildingClass::DestroyNthAnim(BuildingAnimSlot)
void BuildingClass::DestroyNthAnim(BuildingAnimSlot slot)
{
	// The animation is deleted through its vtable (slot 8, the deleting
	// destructor) after its pointer is cleared. No other slot value is
	// checked; None (-1) would read the word before the array.
	if (slot == BuildingAnimSlot::All) {
		for (AnimClass *& anim : Anims) {
			if (anim != nullptr) {
				AnimClass * const doomed = anim;
				anim = nullptr;
				delete doomed;
			}
		}
		return;
	}
	AnimClass *& anim = Anims[static_cast<int>(slot)];
	if (anim != nullptr) {
		AnimClass * const doomed = anim;
		anim = nullptr;
		delete doomed;
	}
}

// gamemd 0x4521C0 BuildingClass::DisableTemporal()
void BuildingClass::DisableTemporal()
{
	HasPower = false;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = true;
			anim->Unpaused = false;
			anim->PausedAnimFrame = anim->Animation.Value;
			anim->UnderTemporal = true;
		}
	}
}

// gamemd 0x452210 BuildingClass::EnableTemporal()
void BuildingClass::EnableTemporal()
{
	HasPower = true;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = false;
			anim->Unpaused = true;
			anim->UnderTemporal = false;
		}
	}
}

#include "abstracttype/abstracttypeclass.h"
#include "buildingtype/buildingtypeclass.h"

// BuildingClass::IsStrange() const at 0x457620: no pseudocode (vtable-only);
// mov ecx, [ecx+0x520]; jmp 0x465D40 (BuildingTypeClass::IsVehicle).
bool BuildingClass::IsStrange() const
{
	return Type->IsVehicle();
}

// BuildingClass::GetType() const at 0x459EE0: no pseudocode (vtable-only);
// mov eax, [ecx+0x520]; ret.
ObjectTypeClass * BuildingClass::GetType() const
{
	return Type;
}

// BuildingClass::GetUIName() const at 0x459ED0: no pseudocode (vtable-only);
// mov eax, [ecx+0x520]; mov eax, [eax+0x60]; ret: the type's UIName, read
// without a null check.
WideChar const * BuildingClass::GetUIName() const
{
	return Type->UIName;
}

// gamemd 0x452630 BuildingClass::CanBeRepaired() const
// (Ghidra's FUN_00452630; the name is the slot's in YRpp's ObjectClass.h)
bool BuildingClass::CanBeRepaired() const
{
	if (Health == 0) {
		return false;
	}
	if (!Type->ClickRepairable) {
		return false;
	}
	if (IsStrange()) { // slot 32: a deployed vehicle
		return false;
	}
	return TechnoClass::CanBeRepaired();
}

// BuildingClass::GetRenderCoords(CoordStruct *) const at 0x459EF0: no
// pseudocode (vtable-only); Location with 128 leptons taken off X and Y.
CoordStruct * BuildingClass::GetRenderCoords(CoordStruct * result) const
{
	result->X = Location.X - 128;
	result->Y = Location.Y - 128;
	result->Z = Location.Z;
	return result;
}

// gamemd 0x44E880 BuildingClass::GetPowerDrain()
int BuildingClass::GetPowerDrain() const
{
	if (IsBeingWarpedOut() || !HasPower) { // slot 117
		return 0;
	}
	int drain = Type->Drain;
	if (HasExtraPowerDrain) {
		drain += Type->ExtraPowerDrain;
	}
	if (UpgradeLevel != 0) {
		for (BuildingTypeClass const * upgrade : Upgrades) {
			if (upgrade != nullptr) {
				drain += upgrade->Drain;
			}
		}
	}
	return drain;
}
