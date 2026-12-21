// Library Delta 6 (Phobos 0.5): "Extra range for chasing and pre-firing";
// delta6.h.
//
// [General] ExtraRange.TargetMoving= (cells, 0.0), ExtraRange.TargetMoving.
// CloseRangeOnly= (no), ExtraRange.FirerMoving= (0.0), ExtraRange.
// Prefiring= (0.0), ExtraRange.Prefiring.IncludeBurst= (yes); a weapon's
// own ExtraRange.TargetMoving=, .FirerMoving=, .Prefiring=,
// .Prefiring.IncludeBurst= ([General]'s; [General]'s TargetMoving only for
// a firer whose type is CloseRange=yes when CloseRangeOnly=yes).
//
// Only the attack's fire test widens (TechnoClass::GetFireError's range
// test, Extra_Range_Reach): a target out of range is in range again with
// the weapon's range plus the bonuses that hold now: TargetMoving while
// the target is a foot that is moving, FirerMoving while the firer is,
// Prefiring while the firer is in its firing sequence (a foot's IsFiring:
// a soldier's fire sequence, a vehicle's FiringSyncFrame wait, an
// aircraft's run; a building's delayed fire, PrismStage or
// DelayBeforeFiring) or, with IncludeBurst, in the middle of a burst.
// Where the unit goes to fire (approach, pathfinding) is unchanged.
// Modelled: the bonuses that hold add up (the page does not say); an
// occupant's range (OccupyWeaponRange=, which replaces the weapon's) is
// not widened; a range of -512 (everywhere) needs none.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <optional>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Range_Keys
{
	std::optional<double> TargetMoving;
	std::optional<double> FirerMoving;
	std::optional<double> Prefiring;
	std::optional<bool> IncludeBurst;
};

double targetMoving = 0.0;
bool closeRangeOnly = false;
double firerMoving = 0.0;
double prefiring = 0.0;
bool includeBurst = true;
std::unordered_map<WeaponTypeClass const *, Range_Keys> weapons;

bool Is_Foot(ObjectClass const * object)
{
	return object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

bool Moving(AbstractClass const * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	ILocomotion * const locomotor = static_cast<FootClass const *>(object)->Locomotor;
	return locomotor != nullptr && locomotor->Is_Moving_Now();
}

bool Prefiring(TechnoClass const * techno, bool burst)
{
	if (burst && techno->CurrentBurstIndex != 0) {
		return true;
	}
	if (Is_Foot(techno)) {
		return static_cast<FootClass const *>(techno)->IsFiring;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
		return building->PrismStage != 0 || building->DelayBeforeFiring > 0;
	}
	return false;
}

int Leptons(double cells)
{
	return FPU::Ftol(FPU::Chop_Multiply(cells, 256.0));
}

} // namespace

void Read_Extra_Range_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	targetMoving = ini->ReadDouble("General", "ExtraRange.TargetMoving", targetMoving);
	closeRangeOnly = ini->ReadBool("General", "ExtraRange.TargetMoving.CloseRangeOnly", closeRangeOnly);
	firerMoving = ini->ReadDouble("General", "ExtraRange.FirerMoving", firerMoving);
	prefiring = ini->ReadDouble("General", "ExtraRange.Prefiring", prefiring);
	includeBurst = ini->ReadBool("General", "ExtraRange.Prefiring.IncludeBurst", includeBurst);
}

void Read_Extra_Range_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	bool const tm = ini->Exists(section, "ExtraRange.TargetMoving");
	bool const fm = ini->Exists(section, "ExtraRange.FirerMoving");
	bool const pf = ini->Exists(section, "ExtraRange.Prefiring");
	bool const ib = ini->Exists(section, "ExtraRange.Prefiring.IncludeBurst");
	if (!tm && !fm && !pf && !ib) {
		return;
	}
	Range_Keys & keys = weapons[weapon];
	if (tm) {
		keys.TargetMoving = ini->ReadDouble(section, "ExtraRange.TargetMoving", keys.TargetMoving.value_or(0.0));
	}
	if (fm) {
		keys.FirerMoving = ini->ReadDouble(section, "ExtraRange.FirerMoving", keys.FirerMoving.value_or(0.0));
	}
	if (pf) {
		keys.Prefiring = ini->ReadDouble(section, "ExtraRange.Prefiring", keys.Prefiring.value_or(0.0));
	}
	if (ib) {
		keys.IncludeBurst = ini->ReadBool(section, "ExtraRange.Prefiring.IncludeBurst", keys.IncludeBurst.value_or(true));
	}
}

int Extra_Range(TechnoClass const * techno, AbstractClass const * target, WeaponTypeClass const * weapon)
{
	if (!In_Series() || techno == nullptr || weapon == nullptr) {
		return 0;
	}
	static Range_Keys const none;
	auto const found = weapons.find(weapon);
	Range_Keys const & keys = found != weapons.end() ? found->second : none;
	int extra = 0;
	if (Moving(target)) {
		double cells = 0.0;
		if (keys.TargetMoving.has_value()) {
			cells = *keys.TargetMoving;
		} else if (!closeRangeOnly || techno->GetTechnoType()->CloseRange) {
			cells = targetMoving;
		}
		extra += Leptons(cells);
	}
	if (Moving(techno)) {
		extra += Leptons(keys.FirerMoving.value_or(firerMoving));
	}
	if (Prefiring(techno, keys.IncludeBurst.value_or(includeBurst))) {
		extra += Leptons(keys.Prefiring.value_or(prefiring));
	}
	return extra;
}

bool Extra_Range_Reach(TechnoClass * techno, AbstractClass * target, int weaponIndex)
{
	if ((weapons.empty() && targetMoving == 0.0 && firerMoving == 0.0 && prefiring == 0.0) || !In_Series()
		|| techno == nullptr || target == nullptr) {
		return false;
	}
	WeaponStruct * const slot = techno->GetWeapon(weaponIndex);
	WeaponTypeClass * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	if (weapon == nullptr || weapon->Range == -512) {
		return false;
	}
	int const extra = Extra_Range(techno, target, weapon);
	if (extra <= 0) {
		return false;
	}
	// The weapon's range widened for this one test (IsCloseEnough reads it
	// through InRange), then put back.
	int const saved = weapon->Range;
	weapon->Range = saved + extra;
	bool const reached = techno->IsCloseEnough(target, weaponIndex);
	weapon->Range = saved;
	return reached;
}

void Reset_Extra_Range()
{
	targetMoving = 0.0;
	closeRangeOnly = false;
	firerMoving = 0.0;
	prefiring = 0.0;
	includeBurst = true;
	weapons.clear();
}

} // namespace Delta6
} // namespace Library
