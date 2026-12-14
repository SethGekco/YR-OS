// Library Gamma 10 (Ares 0.E): RelativeDamage= ("MAD Tank style" damage;
// new/warheads/relativedamage; gamma10.h).

#include "library/gamma10.h"

#include "ini/iniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma10 {

namespace {

struct RelativeKeys
{
	bool On = false;
	int Buildings = 0;
	int Aircraft = 0;
	int Infantry = 0;
	int Vehicles = 0;
	int Terrain = 0; // RelativeDamage.Terrain= (Gamma 12, Ares 3.0)
};
std::unordered_map<WarheadTypeClass const *, RelativeKeys> Relatives;

int Percent(INIClass * ini, char const * section, char const * key, int known)
{
	int const value = ini->ReadInteger(section, key, known);
	return value < -100 ? -100 : (value > 100 ? 100 : value);
}

// The share for `techno`'s kind: infantry and Organic=yes vehicles the
// infantry's, aircraft and ConsideredAircraft=yes vehicles the
// aircraft's, other vehicles the vehicles', buildings the buildings'.
int Share(RelativeKeys const & keys, TechnoClass const * techno, TechnoTypeClass const * type)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return keys.Infantry;
	case AbstractType::Aircraft:
		return keys.Aircraft;
	case AbstractType::Building:
		return keys.Buildings;
	case AbstractType::Unit:
		if (type->Organic) {
			return keys.Infantry;
		}
		return type->ConsideredAircraft ? keys.Aircraft : keys.Vehicles;
	default:
		return 0;
	}
}

} // namespace

void Read_Relative_Damage(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "RelativeDamage") && !ini->Exists(section, "RelativeDamage.Buildings")
		&& !ini->Exists(section, "RelativeDamage.Aircraft") && !ini->Exists(section, "RelativeDamage.Infantry")
		&& !ini->Exists(section, "RelativeDamage.Vehicles") && !ini->Exists(section, "RelativeDamage.Terrain")) {
		return;
	}
	RelativeKeys & keys = Relatives[warhead];
	keys.On = ini->ReadBool(section, "RelativeDamage", keys.On);
	keys.Buildings = Percent(ini, section, "RelativeDamage.Buildings", keys.Buildings);
	keys.Aircraft = Percent(ini, section, "RelativeDamage.Aircraft", keys.Aircraft);
	keys.Infantry = Percent(ini, section, "RelativeDamage.Infantry", keys.Infantry);
	keys.Vehicles = Percent(ini, section, "RelativeDamage.Vehicles", keys.Vehicles);
	if (Gamma12::In_Series()) {
		keys.Terrain = Percent(ini, section, "RelativeDamage.Terrain", keys.Terrain);
	}
}

bool Relative_Damage(TechnoClass const * techno, WarheadTypeClass const * warhead, int * damage)
{
	if (!In_Series() || techno == nullptr || warhead == nullptr || damage == nullptr || Relatives.empty()) {
		return false;
	}
	auto const found = Relatives.find(warhead);
	if (found == Relatives.end() || !found->second.On) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	int const share = Share(found->second, techno, type);
	if (share == 0) {
		*damage = 0;
		return true;
	}
	// A positive share of the type's Strength, a negative one of the
	// health left; the dummy Damage= gives the sign (a heal stays one).
	long long const base = share > 0 ? type->Strength : techno->Health;
	long long const amount = base * (share > 0 ? share : -share) / 100;
	*damage = static_cast<int>(*damage < 0 ? -amount : amount);
	return false;
}

bool Relative_Terrain_Share(WarheadTypeClass const * warhead, int * share)
{
	if (!In_Series() || warhead == nullptr || share == nullptr || Relatives.empty()) {
		return false;
	}
	auto const found = Relatives.find(warhead);
	if (found == Relatives.end() || !found->second.On) {
		return false;
	}
	*share = found->second.Terrain;
	return true;
}

void Reset_Damage()
{
	Relatives.clear();
}

} // namespace Gamma10
} // namespace Library
