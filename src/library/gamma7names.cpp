// Library Gamma 7 (Ares 0.B): [BuildingType] Fake= (new/buildings/fakes),
// EnemyUIName= (new/enemyuiname) and the houses that infiltrated a
// building; gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "text/stringtable.h"

#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<TechnoTypeClass const *, std::string> EnemyNames; // EnemyUIName= (CSF labels)
std::unordered_set<TechnoTypeClass const *> Fakes;                    // Fake=yes
// Each infiltrated building's (UniqueID) infiltrating houses (ArrayIndex).
std::unordered_map<int, std::unordered_set<int>> Infiltrated;

char const SourceFile[] = "gamma7names.cpp";

} // namespace

void Read_Name_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini->Exists(type->ID, "Fake")) {
		if (ini->ReadBool(type->ID, "Fake", false)) {
			Fakes.insert(type);
		} else {
			Fakes.erase(type);
		}
	}
	if (!ini->Exists(type->ID, "EnemyUIName")) {
		return;
	}
	char label[0x40];
	ini->ReadString(type->ID, "EnemyUIName", "", label, sizeof(label));
	if (label[0] == '\0') {
		EnemyNames.erase(type);
	} else {
		EnemyNames[type] = label;
	}
}

void Note_Infiltrated(BuildingClass const * building, HouseClass const * spyHouse)
{
	if (In_Series() && building != nullptr && spyHouse != nullptr) {
		Infiltrated[building->UniqueID].insert(spyHouse->ArrayIndex);
	}
}

bool Was_Infiltrated(BuildingClass const * building, HouseClass const * house)
{
	if (!In_Series() || building == nullptr || house == nullptr) {
		return false;
	}
	auto const found = Infiltrated.find(building->UniqueID);
	return found != Infiltrated.end() && found->second.count(house->ArrayIndex) != 0;
}

bool Sees_Real_Name(BuildingClass const * building, HouseClass const * viewer)
{
	return viewer == nullptr || viewer == HouseClass::Observer || building->Owner == nullptr
		|| viewer->IsAlliedWith(building->Owner) || Was_Infiltrated(building, viewer);
}

WideChar const * Shown_Name(TechnoClass const * techno, WideChar const * name)
{
	if (!In_Series() || techno == nullptr || EnemyNames.empty() || techno->WhatAmI() != AbstractType::Building) {
		return name;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	auto const found = EnemyNames.find(building->Type);
	if (found == EnemyNames.end() || Sees_Real_Name(building, HouseClass::CurrentPlayer)) {
		return name;
	}
	return StringTable::LoadString(found->second.c_str(), nullptr, SourceFile, 0);
}

WideChar const * Extra_Label(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return nullptr;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	if (Fakes.count(building->Type) != 0) {
		return StringTable::LoadString("TXT_FAKE", nullptr, SourceFile, 0);
	}
	return Money_Label(building);
}

void Reset_Names()
{
	EnemyNames.clear();
	Fakes.clear();
	Infiltrated.clear();
}

} // namespace Gamma7
} // namespace Library
