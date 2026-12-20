#include "techno/technoclass.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"

#include <climits>

// gamemd 0x7012C0 TechnoClass::GetWeaponRange(int) const
int TechnoClass::GetWeaponRange(int weaponIndex) const
{
	TechnoClass * const self = const_cast<TechnoClass *>(this);
	// The slot's weapon is read through the answer without a test, so
	// weapon -1 (a null answer) reads address 0, as in the original.
	WeaponStruct const * const slot = self->GetWeapon(weaponIndex); // slot 254
	if constexpr (Fixes::Enabled) {
		// FIX WeaponRangeNoSlot: the executable reads the weapon through a
		// null slot (weapon -1; address 0, a fault); this answers no
		// weapon.
		if (slot == nullptr) {
			return 0;
		}
	}
	if (slot->WeaponType == nullptr) {
		return 0;
	}
	// LIBRARY Delta4 WeaponRange.Multiplier=, .ExtraRange= (Phobos 0.4),
	// here and for the passengers below.
	int const range = Library::Points
		? Library::Delta4::Attached_Range(this, slot->WeaponType, slot->WeaponType->Range)
		: slot->WeaponType->Range; // +0xB4
	// LIBRARY Delta3 OpenTopped.IgnoreRangefinding= (Phobos 0.3).
	if (!GetTechnoType()->OpenTopped || (Library::Points && Library::Delta3::Ignore_Rangefinding(this))) { // slot 33; +0x5E4
		return range;
	}
	// The passengers' shortest turret weapon range; the walk stops at the
	// first that is not a foot object.
	auto shortest = [&]() {
		int least = INT_MAX;
		for (FootClass * passenger = Passengers.GetFirstPassenger(); passenger != nullptr; // +0x114
				passenger = static_cast<FootClass *>(passenger->NextObject)) { // +0x30
			// LIBRARY Delta3 (Phobos 0.3): the passenger's OpenTransportWeapon=.
			WeaponStruct const * const weapon = Library::Points ? Library::Delta3::Open_Weapon(passenger)
				: passenger->GetTurretWeapon(); // slot 253
			if (weapon->WeaponType != nullptr
				&& (Library::Points ? Library::Delta4::Attached_Range(passenger, weapon->WeaponType, weapon->WeaponType->Range)
									: weapon->WeaponType->Range) < least) {
				least = Library::Points
					? Library::Delta4::Attached_Range(passenger, weapon->WeaponType, weapon->WeaponType->Range)
					: weapon->WeaponType->Range;
			}
			if (passenger->NextObject != nullptr
				&& (passenger->NextObject->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14
				break;
			}
		}
		return least;
	};
	if (range < shortest()) {
		return range;
	}
	return shortest(); // walked again, as written
}

// gamemd 0x710460 TechnoClass::Destroy()
void TechnoClass::Destroy()
{
	if (CaptureManager != nullptr) { // +0x2BC
		CaptureManager->FreeAll(); // 0x472140
	}
}

// gamemd 0x746D60 UnitClass::Destroy()
void UnitClass::Destroy()
{
	Explode(); // 0x738680
	TechnoClass::Destroy();
}

// gamemd 0x707DD0 TechnoClass::GetPointsValue() const
unsigned TechnoClass::GetPointsValue() const
{
	int passengers = 0;
	RulesClass const * const rules = RulesClass::Instance;
	if ((rules->Difficulties[Owner->AIDifficulty].ContentScan // +0x21C; +0x184; +0x1538 + 0x4A
			|| Owner->IQLevel2 >= rules->IQContentScan) // +0x24C; +0x1450
		&& Passengers.FirstPassenger != nullptr) { // +0x118
		for (FootClass * passenger = Passengers.GetFirstPassenger(); passenger != nullptr;
				passenger = static_cast<FootClass *>(passenger->NextObject)) { // +0x30
			passengers += static_cast<int>(passenger->GetPointsValue()); // slot 96
		}
	}
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	return static_cast<unsigned>(type->Points + GetThreatValue() + passengers); // +0x674; slot 176
}

// gamemd 0x707E60 TechnoClass::GetGuardRange(int) const
int TechnoClass::GetGuardRange(int mode) const
{
	if (mode == -1) {
		return -1;
	}
	if (mode == 0) {
		bool const engineer = IsEngineer(); // slot 204
		// LIBRARY Delta6 AreaGuardRange= (Phobos 0.5): on Area Guard.
		if ((Library::Points ? Library::Delta6::Guard_Range(this, GetTechnoType()->GuardRange) : GetTechnoType()->GuardRange) != 0
			&& !engineer) { // slot 33; +0x5B8
			return Library::Points ? Library::Delta6::Guard_Range(this, GetTechnoType()->GuardRange) : GetTechnoType()->GuardRange;
		}
		return 0;
	}
	int range = Library::Points ? Library::Delta6::Guard_Range(this, GetTechnoType()->GuardRange) : GetTechnoType()->GuardRange;
	if (range == 0 && Library::Points && Library::Beta4::Open_Guard_Range(this, &range)) {
		// LIBRARY Beta6 (NPSE 2.0): an open-topped transport's longest.
	} else if (range == 0) {
		// The longer weapon range, asked again for the answer.
		int const secondary = GetWeaponRange(1); // slot 90
		if (GetWeaponRange(0) > secondary) {
			range = GetWeaponRange(0);
		} else {
			range = GetWeaponRange(1);
		}
	}
	range *= 2;
	// LIBRARY Delta6 MaxGuardRange= (Phobos 0.5): the cap.
	if (mode == 2) {
		if (range < 0x700) {
			return 0x700;
		}
		if (range > (Library::Points ? Library::Delta6::Max_Guard_Range(this, 0x1000) : 0x1000)) {
			return Library::Points ? Library::Delta6::Max_Guard_Range(this, 0x1000) : 0x1000;
		}
		return range;
	}
	if (range < 0) {
		return 0;
	}
	if (range > (Library::Points ? Library::Delta6::Max_Guard_Range(this, 0x1000) : 0x1000)) {
		range = Library::Points ? Library::Delta6::Max_Guard_Range(this, 0x1000) : 0x1000;
	}
	return range;
}

namespace {

// A coordinate's cell: each axis divided by 256, rounded toward zero.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

} // namespace

// gamemd 0x6F7660 TechnoClass::TriggersCellInset(AbstractClass *)
bool TechnoClass::TriggersCellInset(AbstractClass * target)
{
	if (!IsAreaFire()) { // slot 248
		return false;
	}
	// The warhead is read through the weapon type without a test, as in
	// the original; IsAreaFire has answered false for a deploy slot
	// without a weapon, so the weapon is there.
	WeaponTypeClass const * const weapon = GetDeployWeapon()->WeaponType; // slot 252
	WarheadTypeClass const * const warhead = weapon->Warhead; // +0xAC, unchecked
	if (warhead == nullptr) {
		return false;
	}
	float const reach = FPU::Chop_To_Float(FPU::Chop_Subtract(warhead->CellSpread, warhead->CellInset)); // +0x124, +0x128
	CoordStruct coords{};
	CellStruct const here = CellOf(*GetCoords(&coords)); // slot 18
	CellStruct const there = CellOf(*target->GetCoords(&coords));
	// The differences are taken as 16-bit values.
	int const dx = static_cast<short>(here.X - there.X);
	int const dy = static_cast<short>(here.Y - there.Y);
	double const squares = static_cast<double>(dx) * dx + static_cast<double>(dy) * dy;
	int const distance = static_cast<short>(FPU::Ftol(Math::sqrt(squares))); // 0x4CAC40, 0x7C5F00
	return !(static_cast<double>(distance) > reach);
}

// gamemd 0x701410 TechnoClass::OnFinishRepair()
void TechnoClass::OnFinishRepair()
{
	Mark(MarkType::Change); // slot 73
	// LIBRARY Delta6 EngineerRepairAmount= (Phobos 0.5): the health the
	// engineer's repair reaches.
	int const strength = Library::Points ? Library::Delta6::Repaired_Health(this, GetTechnoType()->Strength)
										 : GetTechnoType()->Strength; // slot 33; +0xA0
	Health = strength;          // +0x6C
	EstimatedHealth = strength; // +0x70
	if (WhatAmI() != AbstractType::Building) {
		return;
	}
	SetRepairState(0); // slot 103
	double const health = GetHealthPercentage(); // 0x5F5C60
	static_cast<BuildingClass *>(this)->ToggleDamagedAnims(!(health > RulesClass::Instance->ConditionYellow)); // +0x1700; 0x451EE0
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): the damage smoke goes too, as
		// the repair's own step (UpdateRepairs) lets it go above
		// ConditionYellow; gamemd's engineer repair leaves it burning.
		if (Library::Delta6::In_Series() && health > RulesClass::Instance->ConditionYellow
			&& DamageParticleSystem != nullptr) { // +0x310
			DamageParticleSystem->UnInit(); // slot 62
		}
	}
	CoordStruct coords{};
	// LIBRARY Delta6 BuildingRepairedSound= (Phobos 0.5): the type's.
	VocClass::PlayAt(Library::Points ? Library::Delta6::Repaired_Sound(this, RulesClass::Instance->BuildingRepairedSound)
									 : RulesClass::Instance->BuildingRepairedSound,
		*GetCoords(&coords)); // +0x1C4; 0x7509E0
}

// gamemd 0x70F8F0 TechnoClass::ScanForTiberium(CellStruct *, int, int) const
CellStruct * TechnoClass::ScanForTiberium(CellStruct * result, int range, int unknown) const
{
	(void)unknown;
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Nothing found answers the zero cell at 0xB0EA50.
	CellStruct best{InitialValues::g_b0ea50, InitialValues::g_b0ea52};
	CoordStruct where;
	CoordStruct const & position = *GetCoords(&where); // slot 18
	CellStruct const home(static_cast<short>(position.X / 256), static_cast<short>(position.Y / 256));
	if (map.GetCellAt(home)->Land == LandType::Tiberium) { // 0x5657A0; +0xEC
		*result = home;
		return result;
	}
	int bestValue = -1;
	// An ore cell whose ore is worth more than the best so far replaces it
	// (a tie keeps the first found).
	auto consider = [&](CellStruct const & cell) {
		if (map.GetCellAt(cell)->IsTiberiumLand()) { // 0x5657A0, 0x487DF0
			int const value = map.GetCellAt(cell)->GetContainedTiberiumValue(); // 0x485020
			if (value > bestValue) {
				bestValue = value;
				best = cell;
			}
		}
	};
	// Rings 1 .. range-1 around the cell, each side from -ring to ring:
	// top, bottom, left, right; the first ring with any ore ends the search.
	for (int ring = 1; ring < range; ++ring) {
		for (int i = -ring; i <= ring; ++i) {
			consider(CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y - ring)));
			consider(CellStruct(static_cast<short>(home.X + i), static_cast<short>(home.Y + ring)));
			consider(CellStruct(static_cast<short>(home.X - ring), static_cast<short>(home.Y + i)));
			consider(CellStruct(static_cast<short>(home.X + ring), static_cast<short>(home.Y + i)));
		}
		if (bestValue != -1) {
			break;
		}
	}
	*result = best;
	return result;
}
