// Library Gamma 7 (Ares 0.9): super weapons granted and withheld
// (new/superweapons/buildings, availability and range); gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/gamma12.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

// [SuperWeapon] keys, by type.
struct SuperKeys
{
	std::vector<std::string> Required;   // SW.RequiredHouses (empty: all)
	std::vector<std::string> Forbidden;  // SW.ForbiddenHouses
	std::vector<std::string> Aux;        // SW.AuxBuildings (one of them owned)
	std::vector<std::string> Negative;   // SW.NegBuildings (none of them owned)
	std::vector<std::string> Inhibitors; // SW.Inhibitors
	bool AnyInhibitor = false;           // SW.AnyInhibitor
};

std::unordered_map<SuperWeaponTypeClass const *, SuperKeys> Keys;
std::unordered_map<TechnoTypeClass const *, std::vector<std::string>> Listed; // [BuildingType] SuperWeapons
std::unordered_map<TechnoTypeClass const *, int> InhibitorRanges;            // cells

std::vector<std::string> Entries(char const * value)
{
	std::vector<std::string> entries;
	std::string entry;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t const start = entry.find_first_not_of(" \t");
			if (start != std::string::npos) {
				entries.push_back(entry.substr(start, entry.find_last_not_of(" \t") - start + 1));
			}
			entry.clear();
			if (*at == '\0') {
				break;
			}
		} else {
			entry += *at;
		}
	}
	return entries;
}

bool Read_List(INIClass * ini, char const * section, char const * key, std::vector<std::string> & list)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	list = Entries(value);
	return true;
}

bool Named(std::vector<std::string> const & list, char const * id)
{
	for (std::string const & name : list) {
		if (id != nullptr && Game_stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

// Whether the house has a building of one of the named types working
// (ActiveBuildingTypes, as gamemd's own AuxBuilding test reads it; an
// upgrade does not count).
bool Owns_Any(HouseClass const * house, std::vector<std::string> const & names)
{
	HouseClass * const counted = const_cast<HouseClass *>(house); // the counter's read is not const
	for (std::string const & name : names) {
		int const index = BuildingTypeClass::FindIndex(name.c_str());
		if (index != -1 && counted->ActiveBuildingTypes.GetItemCount(index) > 0) {
			return true;
		}
	}
	return false;
}

SuperKeys const * Keys_Of(int index)
{
	if (Keys.empty() || index < 0 || index >= SuperWeaponTypeClass::ArrayCount) {
		return nullptr;
	}
	auto const found = Keys.find(SuperWeaponTypeClass::ArrayItems[index]);
	return found != Keys.end() ? &found->second : nullptr;
}

bool Aux_Met(HouseClass const * house, BuildingTypeClass const * aux)
{
	return aux == nullptr || const_cast<HouseClass *>(house)->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) > 0;
}

bool Live(ObjectClass const * object)
{
	return object != nullptr && object->IsAlive && !object->InLimbo;
}

CellStruct Cell_Under(TechnoClass const * techno)
{
	CoordStruct where;
	techno->GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

} // namespace

void Read_Super_Buildings(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Listed.erase(type);
		InhibitorRanges.erase(type);
	}
	if (type->WhatAmI() == AbstractType::BuildingType) {
		std::vector<std::string> list;
		if (Read_List(ini, type->ID, "SuperWeapons", list)) {
			Listed[type] = list;
		}
	}
	if (ini->Exists(type->ID, "InhibitorRange")) {
		InhibitorRanges[type] = ini->ReadInteger(type->ID, "InhibitorRange", Inhibitor_Range(type));
	}
}

void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Keys.erase(type);
	}
	char const * const section = type->ID;
	SuperKeys keys = Keys.count(type) != 0 ? Keys[type] : SuperKeys{};
	bool any = Read_List(ini, section, "SW.RequiredHouses", keys.Required);
	any = Read_List(ini, section, "SW.ForbiddenHouses", keys.Forbidden) || any;
	any = Read_List(ini, section, "SW.AuxBuildings", keys.Aux) || any;
	any = Read_List(ini, section, "SW.NegBuildings", keys.Negative) || any;
	any = Read_List(ini, section, "SW.Inhibitors", keys.Inhibitors) || any;
	if (ini->Exists(section, "SW.AnyInhibitor")) {
		keys.AnyInhibitor = ini->ReadBool(section, "SW.AnyInhibitor", keys.AnyInhibitor);
		any = true;
	}
	if (any) {
		Keys[type] = keys;
	}
}

bool Listed_Super(BuildingTypeClass const * type, int index)
{
	if (!In_Series() || Listed.empty() || type == nullptr || index < 0 || index >= SuperWeaponTypeClass::ArrayCount) {
		return false;
	}
	auto const found = Listed.find(type);
	return found != Listed.end() && Named(found->second, SuperWeaponTypeClass::ArrayItems[index]->ID);
}

bool Super_Allowed(HouseClass const * house, int index)
{
	if (!In_Series() || house == nullptr) {
		return true;
	}
	// Gamma 12 (Ares 3.0): SW.AllowPlayer=, SW.AllowAI=, SW.Shots=.
	if (!Gamma12::Super_Permitted(house, index)) {
		return false;
	}
	SuperKeys const * const keys = Keys_Of(index);
	if (keys == nullptr) {
		return true;
	}
	char const * const country = house->Type != nullptr ? house->Type->ID : nullptr;
	if (!keys->Required.empty() && !Named(keys->Required, country)) {
		return false;
	}
	if (Named(keys->Forbidden, country)) {
		return false;
	}
	if (!keys->Aux.empty() && !Owns_Any(house, keys->Aux)) {
		return false;
	}
	return keys->Negative.empty() || !Owns_Any(house, keys->Negative);
}

bool Super_Given(HouseClass const * house, int index, bool given, bool * powered)
{
	if (!In_Series() || house == nullptr) {
		return given;
	}
	BuildingTypeClass const * const aux = index >= 0 && index < SuperWeaponTypeClass::ArrayCount
		? SuperWeaponTypeClass::ArrayItems[index]->AuxBuilding
		: nullptr;
	bool found = false;
	bool lit = false;
	for (int i = house->Buildings.Count - 1; i >= 0; --i) {
		BuildingClass const * const building = house->Buildings.Items[i];
		// Delta 3 (Phobos 0.3): a building delivered to limbo counts.
		if (!(Live(building) || Delta3::Limbo_Delivered(building)) || building->Type == nullptr) {
			continue;
		}
		bool grants = building->FirstActiveSWIdx() == index || building->SecondActiveSWIdx() == index
			|| Listed_Super(building->Type, index);
		for (BuildingTypeClass const * upgrade : building->Upgrades) {
			// 0.9: an upgrade's super weapon needs its AuxBuilding too.
			if (upgrade != nullptr && (upgrade->SuperWeapon == index || upgrade->SuperWeapon2 == index)
				&& Aux_Met(house, aux)) {
				grants = true;
			}
		}
		if (grants) {
			found = true;
			lit = lit || building->HasPower;
		}
	}
	// Gamma 12 (Ares 3.0): SW.AlwaysGranted= needs no building.
	if (Gamma12::Always_Granted(house, index)) {
		found = true;
		lit = true;
	}
	found = found && Super_Allowed(house, index);
	if (powered != nullptr) {
		*powered = lit;
	}
	return found;
}

bool Upgrade_Aux_Counts()
{
	return !In_Series();
}

int Detected_Super(BuildingClass const * building, int index)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr) {
		return index;
	}
	if (index != -1 && Super_Allowed(building->Owner, index)) {
		return index;
	}
	// The first listed one the owner may have.
	auto const found = Listed.find(building->Type);
	if (found != Listed.end()) {
		for (std::string const & name : found->second) {
			int const listed = SuperWeaponTypeClass::FindIndex(name.c_str());
			if (listed != -1 && Super_Allowed(building->Owner, listed)) {
				return listed;
			}
		}
	}
	return -1;
}

int Anim_Super(BuildingClass const * building)
{
	int const own = building != nullptr && building->Type != nullptr ? building->Type->SuperWeapon : -1;
	if (!In_Series() || own != -1 || Listed.empty()) {
		return own;
	}
	auto const found = Listed.find(building->Type);
	if (found == Listed.end()) {
		return own;
	}
	// The first listed one the owner may have and no auxiliary building
	// decides (those show no animations).
	for (std::string const & name : found->second) {
		int const listed = SuperWeaponTypeClass::FindIndex(name.c_str());
		// Gamma 12 (Ares 3.0): the Super animation plays whatever
		// restricts the weapon.
		if (listed != -1 && Gamma12::Anim_Unrestricted()) {
			return listed;
		}
		if (listed == -1 || !Super_Allowed(building->Owner, listed)
			|| SuperWeaponTypeClass::ArrayItems[listed]->AuxBuilding != nullptr) {
			continue;
		}
		SuperKeys const * const keys = Keys_Of(listed);
		if (keys != nullptr && (!keys->Aux.empty() || !keys->Negative.empty())) {
			continue;
		}
		return listed;
	}
	return own;
}

int Inhibitor_Range(TechnoTypeClass const * type)
{
	if (!InhibitorRanges.empty()) {
		auto const found = InhibitorRanges.find(type);
		if (found != InhibitorRanges.end()) {
			return found->second;
		}
	}
	return type->Sight; // +0x5E8
}

bool Inhibited(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell)
{
	if (!In_Series() || type == nullptr || firer == nullptr || Keys.empty()) {
		return false;
	}
	auto const found = Keys.find(type);
	if (found == Keys.end() || (!found->second.AnyInhibitor && found->second.Inhibitors.empty())) {
		return false;
	}
	SuperKeys const & keys = found->second;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (!Live(techno) || techno->Owner == nullptr || techno->Owner == firer || firer->IsAlliedWith(techno->Owner)) {
			continue;
		}
		TechnoTypeClass const * const kind = techno->GetTechnoType();
		if (kind == nullptr || !(keys.AnyInhibitor || Named(keys.Inhibitors, kind->ID))) {
			continue;
		}
		if (techno->WhatAmI() == AbstractType::Building) {
			// Online: powered or overpowered, and an engineer in it when
			// the type needs one.
			BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
			if (!(building->HasPower || building->IsOverpowered)
				|| (building->Type->NeedsEngineer && !building->HasEngineer)) {
				continue;
			}
		}
		double const range = Inhibitor_Range(kind);
		CellStruct const at = Cell_Under(techno);
		double const dx = cell.X - at.X;
		double const dy = cell.Y - at.Y;
		if (range >= 0.0 && dx * dx + dy * dy <= range * range) {
			return true;
		}
	}
	return false;
}

bool Inhibits(SuperWeaponTypeClass const * type, TechnoTypeClass const * kind)
{
	if (!In_Series() || type == nullptr || kind == nullptr || Keys.empty()) {
		return false;
	}
	auto const found = Keys.find(type);
	return found != Keys.end() && (found->second.AnyInhibitor || Named(found->second.Inhibitors, kind->ID));
}

void Reset_Supers()
{
	Keys.clear();
	Listed.clear();
	InhibitorRanges.clear();
}

} // namespace Gamma7
} // namespace Library
