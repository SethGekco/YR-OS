#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "runtime/fpu.h"

// gamemd 0x459F40 BuildingClass::Cast(AbstractClass *) (?)
// (Ghidra's FUN_00459F40: the object in ECX. Named by behavior.)
BuildingClass * BuildingClass::Cast(AbstractClass * object)
{
	if (object == nullptr) {
		return nullptr;
	}
	return object->WhatAmI() == AbstractType::Building ? static_cast<BuildingClass *>(object) : nullptr; // slot 11
}

// gamemd 0x459C00 BuildingClass::CanBeSelectedNow() const
// (Ghidra's FUN_00459C00; slot 79 of BuildingClass's vtable.)
bool BuildingClass::CanBeSelectedNow() const
{
	// Only a deployed vehicle is selected like a unit.
	if (!Type->IsVehicle()) { // +0x520
		return false;
	}
	return TechnoClass::CanBeSelectedNow(); // 0x6FC030
}

// gamemd 0x4589C0 BuildingClass::GetStorageStage() const (?)
// (Ghidra's FUN_004589C0. Named by behavior.)
int BuildingClass::GetStorageStage() const
{
	int const stored = FPU::Ftol(Tiberium.GetTotalAmount()); // +0x33C
	if (stored == 0) {
		return 0;
	}
	// Quarters of the type's Storage (asked again, as the original). A
	// type that stores nothing divides by zero there; here it is empty.
	int const capacity = Type->Storage; // +0x800
	if (capacity == 0) {
		return 0;
	}
	return (FPU::Ftol(Tiberium.GetTotalAmount()) << 2) / capacity;
}

// gamemd 0x4587D0 BuildingClass::CreateAndKickOut(ObjectTypeClass *) (?)
// (Ghidra's FUN_004587D0. Named by behavior.)
bool BuildingClass::CreateAndKickOut(ObjectTypeClass * type)
{
	ObjectClass * const made = type->CreateObject(Owner); // type slot 35; +0x21C
	// The cell handed over is the zero cell (0x89C818).
	return KickOutUnit(static_cast<TechnoClass *>(made), CellStruct{0, 0}) != 0; // slot 64
}

// gamemd 0x452170 BuildingClass::SetAnimsTranslucency(int) (?)
// (Ghidra's FUN_00452170. Named by behavior.)
void BuildingClass::SetAnimsTranslucency(int level)
{
	if (level == 15 && VisualCharacter(0, nullptr) == 5) { // slot 26
		level = 16;
	}
	for (AnimClass * const anim : Anims) { // +0x55C
		if (anim != nullptr) {
			anim->TranslucencyLevel = static_cast<unsigned char>(level); // +0x178
		}
	}
}

// gamemd 0x44B760 BuildingClass::Mission_Capture()
// (Slot 133 of BuildingClass's vtable: a jump to MissionClass's body.)
int BuildingClass::Mission_Capture()
{
	return MissionClass::Mission_Capture(); // 0x5B2E50
}

// gamemd 0x44B770 BuildingClass::Mission_Harvest()
// (Slot 137 of BuildingClass's vtable: a jump to MissionClass's body.)
int BuildingClass::Mission_Harvest()
{
	return MissionClass::Mission_Harvest(); // 0x5B2E90
}

#include "airstrike/airstrikeclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "types/weapontypeclass.h"

namespace {

// MERGE: AnimTypeClass::ShouldUseCellDrawer (+0x35C, YRpp's name) is not
// declared in src/animtype/animtypeclass.h yet; until it is, no animation
// takes the palette and light of SetAnimsLight.
template<class Type>
bool ShouldUseCellDrawerOf(Type const * type)
{
	if constexpr (requires { type->ShouldUseCellDrawer; }) {
		return type->ShouldUseCellDrawer;
	} else {
		return false;
	}
}

} // namespace

// gamemd 0x452670 BuildingClass::CanTakeUpgrade(BuildingTypeClass const *, HouseClass const *) const (?)
// (Ghidra's FUN_00452670. Named by behavior.)
bool BuildingClass::CanTakeUpgrade(BuildingTypeClass const * upgrade, HouseClass const * house) const
{
	if (house != Owner) { // +0x21C
		return false;
	}
	if (Platform_Stricmp(upgrade->PowersUpBuilding, Type->ID) != 0) { // +0xE88; +0x24
		return false;
	}
	int const level = upgrade->PowersUpToLevel; // +0x16FC
	if (level == -1) {
		if (static_cast<signed char>(UpgradeLevel) < Type->Upgrades) { // +0x702; +0x14E0
			return true;
		}
	} else if (level < 1 || level > 3) {
		return false;
	}
	return UpgradeLevel == 0;
}

// gamemd 0x451F60 BuildingClass::SetAnimsLight(LightConvertClass *, int) (?)
// (Ghidra's FUN_00451F60. Named by behavior.)
void BuildingClass::SetAnimsLight(LightConvertClass * palette, int tint)
{
	for (AnimClass * const anim : Anims) { // +0x55C
		if (anim == nullptr) {
			continue;
		}
		if (anim->Type != nullptr && ShouldUseCellDrawerOf(anim->Type)) { // +0xC8; +0x35C
			anim->LightConvert = palette; // +0xD4
			anim->TintColor = tint;       // +0xFC
		}
		// As in Mark(Change): the whole array takes the building's
		// translucency again for each animation there is.
		int level = Translucency; // +0x6ED, sign-extended
		if (level == 15 && VisualCharacter(0, nullptr) == 5) { // slot 26
			level = 16;
		}
		for (AnimClass * const other : Anims) {
			if (other != nullptr) {
				other->TranslucencyLevel = static_cast<unsigned char>(level); // +0x178
			}
		}
	}
}

// gamemd 0x4566B0 BuildingClass::GetRadialIndicatorRange()
int BuildingClass::GetRadialIndicatorRange()
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->PsychicDetectionRadius >= 1) { // +0x170C
		return type->PsychicDetectionRadius;
	}
	if (type->GapGenerator) { // +0xCD1
		return GapSuperCharged ? type->SuperGapRadiusInCells : type->GapRadiusInCells; // +0x268; +0xCD3, +0xCD2 (signed bytes)
	}
	if (type->SensorArray || type->CloakGenerator) { // +0x16C8, +0x16C7
		return static_cast<signed char>(type->CloakRadiusInCells); // +0x1707
	}
	// Otherwise the reach of the turret's weapon, in cells (toward zero).
	WeaponStruct const * const weapon = TechnoClass::GetTurretWeapon(); // 0x70E1A0, called directly
	if (IsWeaponSlotFilled(weapon)) {
		int const range = weapon->WeaponType->Range; // +0xB4
		if (range > 0) {
			return (range + ((range >> 31) & 0xFF)) >> 8;
		}
	}
	return 0;
}

// gamemd 0x456FB0 BuildingClass::GetLightIntensity(int) const (?)
// (Ghidra's FUN_00456FB0. Named by behavior.)
int BuildingClass::GetLightIntensity(int intensity) const
{
	int const light = GetFlashingIntensity(intensity); // slot 281
	if (IsIronCurtained() // slot 88
		|| (Airstrike != nullptr
			&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? static_cast<ObjectClass const *>(this) : nullptr))) { // +0x294; +0x50
		return GetEffectTintIntensity(light);
	}
	return light;
}

// gamemd 0x452820 BuildingClass::ListOverpowerer(InfantryClass *) (?)
// (Ghidra's FUN_00452820. Named by behavior.)
void BuildingClass::ListOverpowerer(InfantryClass * infantry)
{
	// DynamicVectorClass::RemoveItem after the search (slot 4), then
	// AddItem, both inlined: the infantry ends up last, listed once.
	int const index = Overpowerers.FindItemIndex(infantry); // +0x66C
	if (index != -1 && index < Overpowerers.Count) {
		Overpowerers.RemoveItem(index);
	}
	Overpowerers.AddItem(infantry);
}

// gamemd 0x44E3A0 BuildingClass::HasOthersOnFoundation() const (?)
// (Ghidra's FUN_0044E3A0. Named by behavior.)
bool BuildingClass::HasOthersOnFoundation() const
{
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110
	bool others = false;
	for (CellStruct const * offset = GetFoundationData(false); // slot 66
		offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const at{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
		// The first object of the cell's list that is not the building
		// settles the cell.
		for (ObjectClass const * object = MapClass::Instance.GetCellAt(at)->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
			if (object != this) {
				others = true;
				break;
			}
		}
	}
	return others;
}

// gamemd 0x458A00 BuildingClass::BlocksCell(CellClass const *) const (?)
// (Ghidra's FUN_00458A00. Named by behavior.)
bool BuildingClass::BlocksCell(CellClass const * cell) const
{
	if (cell->GetBuilding() != this) {
		return false;
	}
	BuildingTypeClass const * const type = Type;
	if (type->NumberImpassableRows == -1) { // +0x1620
		return true;
	}
	if (type->Bunker && BunkerLinkedItem != nullptr) { // +0x16AB; +0x2E4
		return true;
	}
	// The first NumberImpassableRows columns of the footprint block.
	int const column = cell->MapCoords.X; // +0x24
	CellStruct temporary;
	return column < type->NumberImpassableRows + GetMapCoords(&temporary)->X; // slot 110
}

#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"

namespace {

// MERGE: InfantryTypeClass::OccupyWeapon (+0xE04) and EliteOccupyWeapon
// (+0xE20), YRpp's names (two WeaponStructs), are not declared in
// src/infantrytype/infantrytypeclass.h yet; until they are, a firing
// occupant has none and fires its own weapon 0.
template<class Type>
WeaponStruct * OccupyWeaponOf(Type * type, bool elite)
{
	if constexpr (requires { type->OccupyWeapon; type->EliteOccupyWeapon; }) {
		return elite ? &type->EliteOccupyWeapon : &type->OccupyWeapon;
	} else {
		(void)type;
		(void)elite;
		return nullptr;
	}
}

} // namespace

// gamemd 0x4526F0 BuildingClass::GetWeapon(int)
// (Ghidra's FUN_004526F0; slot 254 of BuildingClass's vtable.)
WeaponStruct * BuildingClass::GetWeapon(int index)
{
	// An upgrade that has the weapon comes first. (The count is a signed
	// byte and nothing keeps the original inside the three slots; here the
	// walk ends with the array.)
	int const count = static_cast<signed char>(UpgradeLevel); // +0x702
	for (int i = 0; i < count && i < 3; ++i) {
		if (Upgrades[i] != nullptr) { // +0x5EC
			WeaponStruct * const weapon = Upgrades[i]->GetWeapon(index); // 0x7177C0
			if (weapon->WeaponType != nullptr) {
				return weapon;
			}
		}
	}
	// A garrison that fires: the firing occupant's occupy weapon (the
	// elite one for an elite soldier), or its own weapon 0 without one.
	if (!CanOccupyFire() || Occupants.Count <= FiringOccupantIndex) { // slot 256; +0x694, +0x69C
		return TechnoClass::GetWeapon(index); // 0x70E140
	}
	InfantryClass * const occupant = Occupants.Items[FiringOccupantIndex]; // +0x688
	bool const elite = occupant->Veterancy.IsElite(); // +0x150
	WeaponStruct * const weapon = OccupyWeaponOf(occupant->Type, elite); // +0x6C0
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return occupant->GetWeapon(0); // slot 254
	}
	return weapon;
}
