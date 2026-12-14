#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.8's academies (new/academy:
// [BuildingType] Academy.InfantryVeterancy=, .AircraftVeterancy=,
// .VehicleVeterancy=, .BuildingVeterancy=, .Types=, .Ignore=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

enum { Academy_Infantry, Academy_Aircraft, Academy_Vehicle, Academy_Building };

struct AcademyKeys
{
	double Bonus[4] = {};
	std::vector<std::string> Types;  // empty: all
	std::vector<std::string> Ignore;
};

std::unordered_map<ObjectTypeClass const *, AcademyKeys> Academies;

void Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x400];
	ini->ReadString(section, key, "", value, sizeof(value));
	names.clear();
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		if (length != 0 && Game_stricmp(piece, "none") != 0) {
			names.emplace_back(piece);
		}
	}
}

bool Listed(std::vector<std::string> const & names, char const * id)
{
	for (std::string const & name : names) {
		if (Game_stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

// Which bonus a techno takes: infantry and Organic=yes vehicles the
// infantry's, aircraft and ConsideredAircraft=yes vehicles the aircraft's,
// other vehicles the vehicles', buildings the buildings'.
int Academy_Kind(TechnoClass const * techno, TechnoTypeClass const * type)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return Academy_Infantry;
	case AbstractType::Aircraft:
		return Academy_Aircraft;
	case AbstractType::Building:
		return Academy_Building;
	case AbstractType::Unit:
		if (type->Organic) { // +0xD97
			return Academy_Infantry;
		}
		return type->ConsideredAircraft ? Academy_Aircraft : Academy_Vehicle; // +0xD96
	default:
		return -1;
	}
}

} // namespace

void Read_Academy_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Academies.erase(object);
	}
	char const * const section = type->ID;
	static char const * const Keys[4] = {"Academy.InfantryVeterancy", "Academy.AircraftVeterancy",
		"Academy.VehicleVeterancy", "Academy.BuildingVeterancy"};
	bool given = ini->Exists(section, "Academy.Types") || ini->Exists(section, "Academy.Ignore");
	for (char const * key : Keys) {
		given = given || ini->Exists(section, key);
	}
	if (!given) {
		return;
	}
	AcademyKeys & keys = Academies[object];
	for (int kind = 0; kind < 4; ++kind) {
		keys.Bonus[kind] = ini->ReadDouble(section, Keys[kind], keys.Bonus[kind]);
	}
	Read_Names(ini, section, "Academy.Types", keys.Types);
	Read_Names(ini, section, "Academy.Ignore", keys.Ignore);
}

double Academy_Bonus(TechnoClass const * techno)
{
	if (!In_Series() || Academies.empty() || techno == nullptr || techno->Owner == nullptr) {
		return 0.0;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr || !type->Trainable) { // +0xC8E
		return 0.0;
	}
	int const kind = Academy_Kind(techno, type);
	if (kind < 0) {
		return 0.0;
	}
	// The best of the owner's academies (no stacking).
	double best = 0.0;
	DynamicVectorClass<BuildingClass *> const & buildings = techno->Owner->Buildings; // +0x68
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass const * const building = buildings.Items[i];
		if (building == nullptr || building == techno || !building->IsAlive || building->InLimbo
			|| building->Type == nullptr) {
			continue;
		}
		auto const found = Academies.find(building->Type);
		if (found == Academies.end()) {
			continue;
		}
		AcademyKeys const & keys = found->second;
		if (Listed(keys.Ignore, type->ID) || (!keys.Types.empty() && !Listed(keys.Types, type->ID))) {
			continue;
		}
		if (keys.Bonus[kind] > best) {
			best = keys.Bonus[kind];
		}
	}
	return best > 2.0 ? 2.0 : best;
}

void Academy(TechnoClass * techno)
{
	// Gamma 11 (Ares 2.0): what a spy made the house build veteran.
	Gamma11::Spied_Veteran(techno);
	double const bonus = Academy_Bonus(techno);
	// An object promoted further already keeps its level.
	if (bonus > 0.0 && techno->Veterancy.Veterancy < bonus) { // +0x150
		techno->Veterancy.Veterancy = static_cast<float>(bonus);
	}
}

void Reset_Academy()
{
	Academies.clear();
}

} // namespace Gamma6
} // namespace Library
