// Not game functions: library Gamma 2 (Ares 0.2), factories and cloning:
// [InfantryOrVehicle] BuiltAt=, Cloneable=, ClonedAt=; [BuildingType]
// Factory.ExplicitOnly=, CloningFacility= (docs/LIBRARIES.md, "Gamma 2";
// see gamma2.h). Library Beta 6 (NPSE 2.0) shares CloningFacility= and
// Cloneable= (Cloning_On).
#include "library/gamma2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/beta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

struct MadeKeys
{
	std::vector<std::string> BuiltAt; // BuildingType IDs
	bool Cloneable = true;
	std::vector<std::string> ClonedAt;
};

struct FactoryKeys
{
	bool ExplicitOnly = false;
	bool CloningFacility = false;
};

std::unordered_map<ObjectTypeClass const *, MadeKeys> Made;
std::unordered_map<BuildingTypeClass const *, FactoryKeys> Factories;
int LastCloned = -1; // the UniqueID of the last original cloned

bool Same(char const * a, std::string const & b)
{
	std::size_t const length = std::strlen(a);
	if (length != b.size()) {
		return false;
	}
	for (std::size_t i = 0; i < length; ++i) {
		if (std::toupper(static_cast<unsigned char>(a[i])) != std::toupper(static_cast<unsigned char>(b[i]))) {
			return false;
		}
	}
	return true;
}

bool Listed(std::vector<std::string> const & names, BuildingTypeClass const * type)
{
	for (std::string const & name : names) {
		if (Same(type->ID, name)) {
			return true;
		}
	}
	return false;
}

std::vector<std::string> Names(char const * value)
{
	std::vector<std::string> names;
	std::string name;
	for (char const * c = value;; ++c) {
		if (*c == ',' || *c == 0) {
			std::size_t const first = name.find_first_not_of(" \t");
			std::size_t const last = name.find_last_not_of(" \t");
			if (first != std::string::npos) {
				std::string const trimmed = name.substr(first, last - first + 1);
				if (!Same("none", trimmed)) {
					names.push_back(trimmed);
				}
			}
			name.clear();
			if (*c == 0) {
				break;
			}
		} else {
			name += *c;
		}
	}
	return names;
}

FactoryKeys const * Factory_Keys(BuildingTypeClass const * type)
{
	auto const found = Factories.find(type);
	return found != Factories.end() ? &found->second : nullptr;
}

bool Cloning_Facility(BuildingTypeClass const * type)
{
	FactoryKeys const * const keys = Factory_Keys(type);
	return keys != nullptr && keys->CloningFacility;
}

// The series, or Beta 6 (NPSE 2.0's CloningFacility= and Cloneable= only:
// no BuiltAt=, ClonedAt=, Factory.ExplicitOnly=; no ships).
bool Cloning_On()
{
	return In_Series() || Beta4::NPSE2();
}

} // namespace

void Read_Factory_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!Cloning_On() || type == nullptr || ini == nullptr) {
		return;
	}
	bool const ares = In_Series();
	char const * const section = type->ID;
	char value[512] = {};
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::BuildingType) {
		if ((ares && ini->Exists(section, "Factory.ExplicitOnly")) || ini->Exists(section, "CloningFacility")) {
			FactoryKeys & keys = Factories[static_cast<BuildingTypeClass const *>(type)];
			if (ares) {
				keys.ExplicitOnly = ini->ReadBool(section, "Factory.ExplicitOnly", keys.ExplicitOnly);
			}
			keys.CloningFacility = ini->ReadBool(section, "CloningFacility", keys.CloningFacility);
		}
		return;
	}
	if (kind != AbstractType::InfantryType && kind != AbstractType::UnitType) {
		return;
	}
	bool const builtAt = ares && ini->ReadString(section, "BuiltAt", "", value, sizeof(value)) != 0;
	bool const cloneable = ini->Exists(section, "Cloneable");
	char cloned[512] = {};
	bool const clonedAt = ares && ini->ReadString(section, "ClonedAt", "", cloned, sizeof(cloned)) != 0;
	if (!builtAt && !cloneable && !clonedAt) {
		return;
	}
	MadeKeys & keys = Made[type];
	if (builtAt) {
		keys.BuiltAt = Names(value);
	}
	keys.Cloneable = ini->ReadBool(section, "Cloneable", keys.Cloneable);
	if (clonedAt) {
		keys.ClonedAt = Names(cloned);
	}
}

bool Built_At(ObjectTypeClass const * type, BuildingClass const * building)
{
	if (!In_Series() || (Made.empty() && Factories.empty()) || building == nullptr || building->Type == nullptr) {
		return true;
	}
	auto const found = Made.find(type);
	if (found != Made.end() && !found->second.BuiltAt.empty()) {
		return Listed(found->second.BuiltAt, building->Type);
	}
	FactoryKeys const * const keys = Factory_Keys(building->Type);
	return keys == nullptr || !keys->ExplicitOnly;
}

bool Clones()
{
	return Cloning_On();
}

void Cloned(BuildingClass * factory, TechnoClass * techno, int result)
{
	if (!Cloning_On() || result != 2 || factory == nullptr || techno == nullptr || factory->Type == nullptr
		|| factory->Owner == nullptr) {
		return;
	}
	AbstractType const kind = techno->WhatAmI();
	AbstractType const madeKind = kind == AbstractType::Infantry ? AbstractType::InfantryType
		: kind == AbstractType::Unit							 ? AbstractType::UnitType
																 : AbstractType::None;
	if (madeKind == AbstractType::None || factory->Type->Factory != madeKind || factory->Type->Cloning
		|| Cloning_Facility(factory->Type)) {
		return;
	}
	// A busy war factory lends its product to another: cloned once.
	if (techno->UniqueID == LastCloned) {
		return;
	}
	LastCloned = techno->UniqueID;
	TechnoTypeClass * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return;
	}
	auto const found = Made.find(type);
	MadeKeys const * const keys = found != Made.end() ? &found->second : nullptr;
	if (keys != nullptr && !keys->Cloneable) {
		return;
	}
	HouseClass * const house = factory->Owner;
	std::vector<BuildingClass *> vats;
	if (keys != nullptr && !keys->ClonedAt.empty()) {
		for (int i = 0; i < house->Buildings.Count; ++i) {
			BuildingClass * const building = house->Buildings.Items[i];
			if (building != nullptr && !building->InLimbo && building->Type != nullptr
				&& building->Type->Factory == AbstractType::None && Listed(keys->ClonedAt, building->Type)) {
				vats.push_back(building);
			}
		}
	} else if (kind == AbstractType::Infantry) {
		for (int i = 0; i < house->CloningVats.Count; ++i) {
			vats.push_back(house->CloningVats.Items[i]);
		}
	} else {
		for (int i = 0; i < house->Buildings.Count; ++i) {
			BuildingClass * const building = house->Buildings.Items[i];
			if (building != nullptr && !building->InLimbo && building->Type != nullptr
				&& building->Type->Factory == AbstractType::None && Cloning_Facility(building->Type)
				&& (In_Series() ? building->Type->Naval == type->Naval : !type->Naval && !building->Type->Naval)) {
				vats.push_back(building);
			}
		}
	}
	for (BuildingClass * const vat : vats) {
		// Delta 6 (Phobos 0.5): Cloning.Powered=.
		if (vat == nullptr || !Delta6::Vat_Clones(vat)) {
			continue;
		}
		// Gamma 12 (Ares 3.0): ClonedAs=.
		TechnoClass * const copy = static_cast<TechnoClass *>(Gamma12::Clone_Type(type)->CreateObject(vat->Owner));
		if (copy == nullptr) {
			continue;
		}
		vat->KickOutUnit(copy, CellStruct{InitialValues::g_89c818, InitialValues::g_89c81a});
		// A blocked vat: the clone is lost.
		if (copy->InLimbo) {
			copy->UnInit();
		} else {
			// Beta 4 to 6's fix 3 (NPatch Extended): the vat's own sound.
			Beta4::Clone_Sound(vat);
		}
	}
}

void Reset_Factories()
{
	Made.clear();
	Factories.clear();
	LastCloned = -1;
}

} // namespace Gamma2
} // namespace Library
