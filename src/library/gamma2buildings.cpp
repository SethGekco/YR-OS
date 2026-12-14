// Not game functions: library Gamma 2 (Ares 0.2), keys around buildings:
// [BuildingType] CanBeOccupiedBy=, LightningRod=, LightningRod.Modifier=
// and [UnitType] PoweredBy= (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "abstract/abstractclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/alpha5.h"
#include "library/gamma1.h"
#include "map/mapclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

struct RodKeys
{
	bool Rod = false;       // LightningRod=
	double Modifier = 1.0;  // LightningRod.Modifier=
};

// By the type's ID, upper case.
std::unordered_map<std::string, std::vector<InfantryTypeClass const *>> Occupiers; // CanBeOccupiedBy=
std::unordered_map<std::string, RodKeys> Rods;
std::unordered_map<std::string, std::vector<BuildingTypeClass const *>> PoweredBy; // PoweredBy=
bool Lightning = false; // a bolt deals its damage (LightningStorm::Strike2)

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

// A list key's names (blanks trimmed); false when the key is not given.
bool Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	names.clear();
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string name;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t start = 0;
			while (start < name.size() && (name[start] == ' ' || name[start] == '\t')) {
				++start;
			}
			std::size_t end = name.size();
			while (end > start && (name[end - 1] == ' ' || name[end - 1] == '\t')) {
				--end;
			}
			if (end > start) {
				names.push_back(name.substr(start, end - start));
			}
			name.clear();
			if (*at == '\0') {
				break;
			}
			continue;
		}
		name += *at;
	}
	return true;
}

std::vector<BuildingTypeClass const *> const * Powering(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || PoweredBy.empty() || techno->WhatAmI() != AbstractType::Unit) {
		return nullptr;
	}
	auto const found = PoweredBy.find(Upper(static_cast<UnitClass const *>(techno)->Type->ID));
	return found != PoweredBy.end() ? &found->second : nullptr;
}

RodKeys const * Rod_Of(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr || Rods.empty()) {
		return nullptr;
	}
	auto const found = Rods.find(Upper(building->Type->ID));
	return found != Rods.end() && found->second.Rod ? &found->second : nullptr;
}

bool Is_Techno(AbstractType kind)
{
	return kind == AbstractType::Building || kind == AbstractType::Unit || kind == AbstractType::Infantry
		|| kind == AbstractType::Aircraft;
}

} // namespace

void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	std::string const id = Upper(type->ID);
	std::vector<std::string> names;
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::BuildingType) {
		if (Read_Names(ini, type->ID, "CanBeOccupiedBy", names)) {
			std::vector<InfantryTypeClass const *> list;
			for (std::string const & name : names) {
				int const index = InfantryTypeClass::FindIndex(name.c_str());
				if (index != -1) {
					list.push_back(InfantryTypeClass::Array.Items[index]);
				}
			}
			if (list.empty()) {
				Occupiers.erase(id); // empty, or no name an infantry type has: anybody
			} else {
				Occupiers[id] = list;
			}
		}
		if (ini->Exists(type->ID, "LightningRod") || ini->Exists(type->ID, "LightningRod.Modifier")) {
			RodKeys & keys = Rods[id];
			keys.Rod = ini->ReadBool(type->ID, "LightningRod", keys.Rod);
			keys.Modifier = ini->ReadDouble(type->ID, "LightningRod.Modifier", keys.Modifier);
		}
	} else if (kind == AbstractType::UnitType) {
		if (Read_Names(ini, type->ID, "PoweredBy", names)) {
			std::vector<BuildingTypeClass const *> list;
			for (std::string const & name : names) {
				int const index = BuildingTypeClass::FindIndex(name.c_str());
				if (index != -1) {
					list.push_back(BuildingTypeClass::Array.Items[index]);
				}
			}
			if (list.empty()) {
				PoweredBy.erase(id);
			} else {
				PoweredBy[id] = list;
			}
		}
	}
}

bool May_Occupy(BuildingTypeClass const * building, InfantryTypeClass const * soldier)
{
	if (!In_Series() || building == nullptr || soldier == nullptr || Occupiers.empty()) {
		return true;
	}
	auto const found = Occupiers.find(Upper(building->ID));
	if (found == Occupiers.end()) {
		return true;
	}
	return std::find(found->second.begin(), found->second.end(), soldier) != found->second.end();
}

bool Powered(TechnoClass const * techno)
{
	std::vector<BuildingTypeClass const *> const * const list = Powering(techno);
	if (list == nullptr || techno->Owner == nullptr) {
		return true;
	}
	DynamicVectorClass<BuildingClass *> const & buildings = techno->Owner->Buildings;
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass const * const building = buildings.Items[i];
		if (building == nullptr || building->InLimbo || !building->IsAlive) {
			continue;
		}
		if (std::find(list->begin(), list->end(), building->Type) != list->end() && building->IsPowerOnline()) {
			return true;
		}
	}
	return false;
}

void Power_By(UnitClass * unit)
{
	if (unit == nullptr || unit->InLimbo || Powering(unit) == nullptr) {
		return;
	}
	if (!Powered(unit)) {
		if (!unit->Deactivated) {
			unit->Deactivate();
		}
		return;
	}
	// Back on, unless Operator=, a robot tank's control centre or a
	// killed driver keeps it off.
	if (unit->Deactivated && Gamma1::Operated(unit) && !Neutralised(unit)
		&& !(unit->Type->PoweredUnit && !unit->Owner->GainedPoweredCenter(unit->Type))) {
		unit->Reactivate();
	}
}

CellStruct Rod_Cell(CellStruct cell)
{
	if (!In_Series() || Rods.empty() || Alpha5::Storm_Ignores_Rods()) {
		return cell;
	}
	long long const x = cell.X * 256 + 128;
	long long const y = cell.Y * 256 + 128;
	ObjectClass * nearest = nullptr;
	long long best = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			if (!MapClass::Instance.CoordinatesLegal(at)) {
				continue;
			}
			CellClass const * const around = MapClass::Instance.GetCellAt(at);
			if (around == nullptr) {
				continue;
			}
			for (ObjectClass * object = around->FirstObject; object != nullptr; object = object->NextObject) {
				if (!Is_Techno(object->WhatAmI())) {
					continue;
				}
				CoordStruct where;
				object->GetCoords(&where);
				long long const ox = where.X - x;
				long long const oy = where.Y - y;
				long long const distance = ox * ox + oy * oy;
				if (nearest == nullptr || distance < best) {
					nearest = object;
					best = distance;
				}
			}
		}
	}
	if (nearest == nullptr || nearest->WhatAmI() != AbstractType::Building
		|| Rod_Of(static_cast<BuildingClass const *>(nearest)) == nullptr) {
		return cell;
	}
	CoordStruct centre;
	nearest->GetCoords(&centre);
	return CellStruct{static_cast<short>(centre.X / 256), static_cast<short>(centre.Y / 256)};
}

void Lightning_Damage(bool on)
{
	Lightning = on && In_Series() && !Alpha5::Storm_Ignores_Rods();
}

void Rod_Damage(BuildingClass const * building, int * damage)
{
	if (!Lightning || damage == nullptr) {
		return;
	}
	if (RodKeys const * const keys = Rod_Of(building)) {
		*damage = static_cast<int>(*damage * keys->Modifier);
	}
}

void Reset_Buildings()
{
	Occupiers.clear();
	Rods.clear();
	PoweredBy.clear();
	Lightning = false;
}

} // namespace Gamma2
} // namespace Library
