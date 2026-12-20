#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "library/beta4.h"
#include "library/delta1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "runtime/fixes.h"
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
	// Quarters of the type's Storage (asked again, as the executable). A
	// type that stores nothing divides by zero.
	int const capacity = Type->Storage; // +0x800
	if constexpr (Fixes::Enabled) {
		// FIX StorageStageNoStorage: the executable divides by the type's
		// Storage, a divide fault for a type that stores nothing holding
		// ore; this answers 0 (empty).
		if (capacity == 0) {
			return 0;
		}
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

// gamemd 0x452670 BuildingClass::CanTakeUpgrade(BuildingTypeClass const *, HouseClass const *) const (?)
// (Ghidra's FUN_00452670. Named by behavior.)
bool BuildingClass::CanTakeUpgrade(BuildingTypeClass const * upgrade, HouseClass const * house) const
{
	// LIBRARY Delta1 PowersUp.Owner=, PowersUp.Buildings= (Phobos 0.1).
	if (Library::Points ? !Library::Delta1::Upgrade_Owner(upgrade, house, Owner) : house != Owner) { // +0x21C
		return false;
	}
	if (Library::Points ? !Library::Delta1::Upgrade_Fits(upgrade, Type)
						: Platform_Stricmp(upgrade->PowersUpBuilding, Type->ID) != 0) { // +0xE88; +0x24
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
		if (anim->Type != nullptr && anim->Type->ShouldUseCellDrawer) { // +0xC8; +0x35C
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 RadialIndicatorRadius= (Ares 3.0).
		int const given = Library::Gamma12::Radial_Radius(type);
		if (given != -1) {
			return given;
		}
	}
	if (type->PsychicDetectionRadius >= 1) { // +0x170C
		return type->PsychicDetectionRadius;
	}
	if (type->GapGenerator) { // +0xCD1
		// LIBRARY Gamma12 gap radius above 127 (Ares 3.0).
		if constexpr (Library::Points) {
			return Library::Gamma12::Gap_Radius(type, GapSuperCharged ? type->SuperGapRadiusInCells : type->GapRadiusInCells,
				GapSuperCharged);
		}
		return GapSuperCharged ? type->SuperGapRadiusInCells : type->GapRadiusInCells; // +0x268; +0xCD3, +0xCD2 (signed bytes)
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 (Ares 0.5): a sensor array's ring, its SensorsSight.
		int const sensors = Library::Gamma5::Sensor_Radius(type);
		if (sensors != -1) {
			return sensors;
		}
		// LIBRARY Beta4 fix 53 (NPatch Extended): the same ring.
		int const npext = Library::Beta4::Sensor_Radius(type);
		if (npext != -1) {
			return npext;
		}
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

// gamemd 0x459CA0 BuildingClass::HasFreeOutsideCell() const (?)
// (Ghidra's FUN_00459CA0. Named by behavior.)
bool BuildingClass::HasFreeOutsideCell() const
{
	CellStruct const * offset = Type->FoundationOutside; // +0x520; +0xED4
	CellStruct temporary;
	CellStruct const origin = *GetMapCoords(&temporary); // slot 110
	if (offset == nullptr) {
		return false;
	}
	for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const at{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
		if (!MapClass::Instance.CoordinatesLegal(at)) { // 0x87F7E8; 0x568300
			continue;
		}
		if (MapClass::Instance.GetCellAt(at)->FirstObject != nullptr) { // 0x5657A0; +0xE4
			continue;
		}
		// Foot, no one ignored, any zone, Normal, any level, a bridge.
		if (MapClass::Instance.GetCellAt(at)->IsClearToMove(0, false, false, -1, MovementZone::Normal, -1, true)) { // 0x4834A0
			return true;
		}
	}
	return false;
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

// gamemd 0x4526F0 BuildingClass::GetWeapon(int)
// (Ghidra's FUN_004526F0; slot 254 of BuildingClass's vtable.)
WeaponStruct * BuildingClass::GetWeapon(int index)
{
	// An upgrade that has the weapon comes first. The count is a signed
	// byte the executable walks unchecked. Modelling: the walk also ends
	// with the three slots (+0x5EC to +0x5F8), which the executable does
	// not test.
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
	WeaponStruct * const weapon = elite ? &occupant->Type->EliteOccupyWeapon : &occupant->Type->OccupyWeapon; // +0x6C0, +0xE20 / +0xE04
	if (weapon->WeaponType == nullptr) {
		return occupant->GetWeapon(0); // slot 254
	}
	return weapon;
}

#include "game/globals.h"
#include "house/houseclass.h"
#include "laserdraw/laserdrawclass.h"
#include "rules/rulesclass.h"

// gamemd 0x44ABD0 BuildingClass::FireLaser(CoordStruct)
void BuildingClass::FireLaser(CoordStruct coords)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Prism forwarding (Ares 0.2): the support beam and
		// the power it carries.
		if (Library::Gamma2::Prism_Support_Beam(this, coords)) {
			return;
		}
	}
	CoordStruct muzzle;
	GetFLH(&muzzle, 0, CoordStruct{0, 0, 0}); // slot 44
	// operator new(0x5C); the beam lists itself.
	LaserDrawClass * const laser = new LaserDrawClass(muzzle, coords, 0, 1, Owner->LaserColor, ColorStruct{0, 0, 0},
		ColorStruct{0, 0, 0},
		// LIBRARY Beta6 PrismSupportDuration= per building (NPSE 2.0).
		Library::Points ? Library::Beta4::Prism_Duration(this) : RulesClass::Instance->PrismSupportDuration,
		false, true, 1.0f, 0.0f); // +0x21C, +0x56FC; +0x4A8; 0x54FE60
	laser->IsHouseColor = true; // +0x20
	laser->Thickness = 3;       // +0x1C
	SupportingPrisms = 0; // +0x664
	RearmTimer.StartTime = Unsorted::CurrentFrame; // +0x2EC; 0xA8ED84
	RearmTimer.Clock = coords.Y; // quirk kept: the stack word under the temporary timer
	RearmTimer.TimeLeft = RulesClass::Instance->PrismSupportDelay; // +0x4A4
	if constexpr (Library::Points) {
		// LIBRARY Beta4 PrismSupportDelayVeteran=, PrismSupportDelayElite=
		// (NPExt 7): by the supporting tower's rank.
		RearmTimer.TimeLeft = Library::Beta4::Prism_Support_Delay(this, RulesClass::Instance->PrismSupportDelay);
	}
}

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "runtime/math.h"

// gamemd 0x43B4C0 BuildingClass::PsychicDetects(HouseClass const *, CellClass const *) (?)
bool BuildingClass::PsychicDetects(HouseClass const * house, CellClass const * cell)
{
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (player->IsAlliedWith(house)) { // 0x4F9A50
		return false;
	}
	DynamicVectorClass<BuildingClass *> const & detectors = player->PsychicDetectionBuildings; // +0x128
	int const count = detectors.Count; // +0x138, read once
	for (int i = 0; i < count; ++i) {
		BuildingClass const * const building = detectors.Items[i]; // +0x12C
		if (!building->IsPowerOnline()) { // slot 212
			continue;
		}
		CoordStruct where;
		building->GetCoords(&where); // slot 18
		CoordStruct centre;
		cell->GetCellCoords(&centre); // 0x480A30
		// The differences in 32 bits, then (x * x + y * y) + z * z in the
		// FPU, stored as a double.
		double const x = static_cast<double>(static_cast<int>(static_cast<unsigned>(where.X) - static_cast<unsigned>(centre.X)));
		double const y = static_cast<double>(static_cast<int>(static_cast<unsigned>(where.Y) - static_cast<unsigned>(centre.Y)));
		double const z = static_cast<double>(static_cast<int>(static_cast<unsigned>(where.Z) - static_cast<unsigned>(centre.Z)));
		double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y)),
			FPU::Chop_Multiply(z, z));
		int const apart = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40, 0x7C5F00
		if (apart <= building->Type->PsychicDetectionRadius * 256) { // +0x520; +0x170C
			return true;
		}
	}
	return false;
}
