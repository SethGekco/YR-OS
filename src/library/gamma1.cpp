#include "library/gamma1.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha8.h"
#include "library/beta4.h"
#include "library/gamma11.h"
#include "library/gamma12a.h"
#include "library/gamma4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

// Not game functions: library Gamma 1's Type 1 fixes (gamma1.h).

namespace Library {
namespace Gamma1 {

namespace {

// Whether `type` is in `list` (a country's veteran list).
template<class List>
bool Listed(List const & list, TechnoTypeClass const * type)
{
	for (int index = 0; index < list.Count; ++index) {
		if (static_cast<TechnoTypeClass const *>(list.Items[index]) == type) {
			return true;
		}
	}
	return false;
}

// Whether the player builds `type` veteran.
bool Builds_Veteran(HouseClass const * player, TechnoTypeClass const * type)
{
	// Gamma 11 (Ares 2.0): spied naval units, aircraft and buildings.
	if (Gamma11::Spied_Builds_Veteran(player, type)) {
		return true;
	}
	HouseTypeClass const * const country = player->Type;
	switch (type->WhatAmI()) {
	case AbstractType::InfantryType:
		return (player->BarracksInfiltrated && type->Trainable)
			|| (country != nullptr && Listed(country->VeteranInfantry, type));
	case AbstractType::UnitType:
		return (player->WarFactoryInfiltrated && type->Trainable && !type->Naval)
			|| (country != nullptr && Listed(country->VeteranUnits, type));
	case AbstractType::AircraftType:
		return country != nullptr && Listed(country->VeteranAircraft, type);
	case AbstractType::BuildingType: {
		// Gamma 12A (Antares): the factory of what it undeploys into.
		int const undeploy = Gamma12A::Undeploy_Veteran(player, type);
		if (undeploy != -1) {
			return undeploy == 1 || Gamma4::Veteran_Building(country, type);
		}
		// Gamma 4 (0.4): the country's VeteranBuildings= too.
		return (player->WarFactoryInfiltrated && type->Trainable && !type->Naval && type->UndeploysInto != nullptr)
			|| Gamma4::Veteran_Building(country, type);
	}
	default:
		return false;
	}
}

} // namespace

bool In_Series()
{
	return Gamma_Series() >= 1;
}

bool Temporal_Gains(TechnoClass const * owner, ObjectClass const * target)
{
	// Beta 4 (NPatch Extended's fix 7): as Gamma 2.
	bool const npext = Beta4::Fix(7);
	if ((!In_Series() && !npext) || owner == nullptr || owner->Owner == nullptr || target == nullptr) {
		return true;
	}
	// Gamma 2 (0.2, "Temporal Warheads Gain Double Experience"): none
	// here at all; the kill's own (RegisterDestruction) pays once.
	if (Gamma_Series() >= 2 || npext) {
		return false;
	}
	return !owner->Owner->IsAlliedWith(target);
}

int Prism_Support_Modifier(int read, bool present)
{
	if (!In_Series() || present) {
		return read;
	}
	return read / 100;
}

bool Delete_Stuck_Mutation()
{
	return In_Series();
}

SHPStruct * Cameo(TechnoTypeClass const * type)
{
	// Beta 4 (NPatch Extended's fixes 82, 83): the same.
	if ((!In_Series() && !Beta4::Fix(82)) || type == nullptr) {
		return nullptr;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player != nullptr && type->AltCameo != nullptr && Builds_Veteran(player, type)) {
		return type->AltCameo;
	}
	return type->Cameo;
}

bool Veteran_Cameo(TechnoTypeClass const * type)
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	return In_Series() && type != nullptr && player != nullptr && Builds_Veteran(player, type);
}

bool Assign_Secret_Labs()
{
	// Beta 4 (NPatch Extended's fix 86): the same.
	if (!In_Series() && !Beta4::Fix(86)) {
		return false;
	}
	DynamicVectorClass<BuildingClass *> const & labs = BuildingClass::SecretLabs;
	for (int i = 0; i < labs.Count; ++i) {
		// Gamma 7 (Ares 0.9): a MultiplayPassive=no owner's only.
		if (Gamma7::Lab_Draws(labs.Items[i])) {
			Draw_Boon(labs.Items[i]);
		}
	}
	return true;
}

bool Skip_Cloaked_Targets()
{
	// Beta 4 (NPatch Extended's fix 9): the same.
	return In_Series() || Beta4::Fix(9);
}

bool May_Guard(TechnoClass const * techno)
{
	// Beta 4 (NPatch Extended's fix 10): the same.
	if (!In_Series() && !Beta4::Fix(10)) {
		return true;
	}
	return techno != nullptr && techno->Owner != nullptr && techno->Owner == HouseClass::CurrentPlayer;
}

void Drop_Parasite(FootClass * parasite, FootClass const * victim)
{
	// Beta 4 (NPatch Extended's fix 26): the same.
	if ((!In_Series() && !Beta4::Fix(26)) || parasite == nullptr || victim == nullptr || !victim->IsInAir()) {
		return;
	}
	parasite->SetHeight(victim->GetHeight());
	parasite->DropAsBomb();
}

bool Hush_Move_Sound(FootClass const * foot)
{
	// Beta 4 (NPatch Extended's fix 19, its first part): the same.
	return (In_Series() || Beta4::Fix(19)) && foot != nullptr && foot->IsBeingManipulated;
}

void Reset()
{
	Reset_Type2();
	Reset_Type2c();
	Reset_Type2d();
	Reset_Type3();
	Reset_Type3f();
	Reset_Sides();
	Reset_Side_Faces();
	Reset_Weapons();
	Reset_Waves();
	Reset_Bombs();
	Reset_Armors();
	Reset_Warheads();
	Reset_Control();
	Reset_Supers();
	Reset_Super_Types();
	Reset_Survivors();
	Reset_Operators();
	Reset_Solid();
	Reset_Trenches();
	Reset_Custom_Foundations();
	Reset_Prerequisites();
	Reset_Spies();
	Reset_Art();
	Reset_Files();
	Reset_Tools();
	Reset_Rmg();
}

} // namespace Gamma1
} // namespace Library
