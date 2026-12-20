// Library Delta 6 (Phobos 0.5): airstrike target eligibility; delta6.h.
//
// [Warhead] AirstrikeTargets= (buildings; a list of none, infantry, units,
// buildings, all): the kinds of target an Airstrike= warhead's weapon
// calls a strike on; an aircraft and a building counted as a vehicle
// (Delta 4's ConsideredVehicle=) are units. [TechnoType] AllowAirstrike=:
// whether a techno of the type may be one; a building's is Delta 4's key
// (CanC4= when not given), any other type's is read here (yes).
//
// From Delta 6 the check is made wherever a weapon with an Airstrike=
// warhead meets a techno, whichever slot the weapon is in (0.5's
// migration notes; gamemd and Phobos up to 0.4 make it only in the
// secondary weapon's choice):
//  - TechnoClass's weapon choice: the secondary weapon against an
//    eligible target (a building still not one that is both a
//    ResourceDestination= and a ResourceGatherer=, as gamemd);
//  - TechnoClass::GetFireError: such a weapon at an ineligible techno is
//    illegal (AirstrikeTargets=all on a primary weapon's warhead brings
//    back gamemd's any target, the types' AllowAirstrike= still asked:
//    modelled);
//  - InfantryClass's MigAttackCursor= cursor over the object;
//  - BulletClass's detonation: no strike is called on an ineligible
//    target (0.5's fix: AllowAirstrike=no did not stop every strike).
// A target that is not a techno (a cell) is not asked (modelled). And
// AirstrikeClass::Launch sends the planes at the target itself, not at
// its cell (the 0.5 page).

#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<WarheadTypeClass const *, unsigned> targets; // AirstrikeTargets= when given
std::unordered_map<TechnoTypeClass const *, bool> allowed;       // a non-building's AllowAirstrike= when given

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return Delta2::AffectsInfantry;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return Delta2::AffectsUnits;
	case AbstractType::Building:
		return Delta4::Target_Vehicle(techno) ? Delta2::AffectsUnits : Delta2::AffectsBuildings;
	default:
		return 0;
	}
}

TechnoClass const * Techno_Of(AbstractClass const * target)
{
	if (target == nullptr || (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	return static_cast<TechnoClass const *>(target);
}

// A techno the warhead may call a strike on.
bool Eligible(WarheadTypeClass const * warhead, TechnoClass const * techno)
{
	auto const kinds = targets.find(warhead);
	unsigned const bits = kinds != targets.end() ? kinds->second : static_cast<unsigned>(Delta2::AffectsBuildings);
	if ((Kind_Of(techno) & bits) == 0) {
		return false;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		return Delta4::Allows_Airstrike(static_cast<BuildingClass const *>(techno)->Type);
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = allowed.find(type);
	return found == allowed.end() || found->second;
}

} // namespace

void Read_Airstrike_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char value[256];
	if (ini->ReadString(warhead->ID, "AirstrikeTargets", "", value, sizeof(value)) > 0) {
		targets[warhead] = Delta2::Read_Affects(value);
	}
}

void Read_Airstrike_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() == AbstractType::BuildingType) {
		return;
	}
	if (ini->Exists(type->ID, "AllowAirstrike")) {
		auto const given = allowed.find(type);
		allowed[type] = ini->ReadBool(type->ID, "AllowAirstrike", given == allowed.end() || given->second);
	}
}

int Airstrike_Weapon(WarheadTypeClass const * warhead, AbstractClass const * target)
{
	if (!In_Series()) {
		return -1;
	}
	TechnoClass const * const techno = Techno_Of(target);
	if (techno == nullptr || !Eligible(warhead, techno)) {
		return 0;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (type->ResourceDestination && type->ResourceGatherer) {
			return 0;
		}
	}
	return 1;
}

bool Airstrike_Allowed(WarheadTypeClass const * warhead, AbstractClass const * target)
{
	if (!In_Series() || warhead == nullptr || !warhead->Airstrike) {
		return true;
	}
	TechnoClass const * const techno = Techno_Of(target);
	return techno == nullptr || Eligible(warhead, techno);
}

int Airstrike_Cursor(WarheadTypeClass const * warhead, AbstractClass const * object)
{
	if (!In_Series()) {
		return -1;
	}
	TechnoClass const * const techno = Techno_Of(object);
	if (techno == nullptr || warhead == nullptr || !Eligible(warhead, techno)) {
		return 0;
	}
	if (techno->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(techno)->Type->InvisibleInGame) {
		return 0;
	}
	return 1;
}

void Reset_Airstrike()
{
	targets.clear();
	allowed.clear();
}

} // namespace Delta6
} // namespace Library
