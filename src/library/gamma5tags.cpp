#include "library/gamma5.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 5, Ares 0.5; type selection groups,
// the unit lost report, enemy insignia and the crew (new/typeselect,
// new/unitlost, new/customizableinsignia, new/survivors,
// new/sidescountries; gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

// A techno type's keys: GroupAs= (empty: the ID), EVA.Lost= (given or
// not; empty for none), Insignia.ShowEnemy= (-1 not given),
// Crew.TechnicianChance= and the building's Crew.EngineerChance= (INT_MIN
// not given).
struct TagKeys
{
	std::string GroupAs;
	bool EvaGiven = false;
	std::string Eva;
	int ShowEnemy = -1;
	int TechnicianChance = INT_MIN;
	int EngineerChance = INT_MIN;
};

std::unordered_map<ObjectTypeClass const *, TagKeys> Tags;
bool UseDeploy = true;     // [General] TypeSelectUseDeploy
bool EnemyInsignia = true; // [General] EnemyInsignia

TagKeys const * Tags_Of(ObjectTypeClass const * type)
{
	if (Tags.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Tags.find(type);
	return found != Tags.end() ? &found->second : nullptr;
}

bool Given(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

std::string Trimmed(char const * text)
{
	std::string value = text;
	std::size_t const first = value.find_first_not_of(" \t");
	if (first == std::string::npos) {
		return std::string();
	}
	std::size_t const last = value.find_last_not_of(" \t");
	return value.substr(first, last - first + 1);
}

// A draw of 0 to 99 below `chance`; none drawn for 0 or less.
bool Draws(int chance)
{
	return chance > 0 && ScenarioClass::Instance->Random.RandomRanged(0, 99) < chance;
}

} // namespace

void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Tags.erase(object);
	}
	char const * const section = type->ID;
	bool const group = Given(ini, section, "GroupAs");
	bool const eva = Given(ini, section, "EVA.Lost");
	bool const insignia = Given(ini, section, "Insignia.ShowEnemy");
	bool const technician = Given(ini, section, "Crew.TechnicianChance");
	bool const engineer = type->WhatAmI() == AbstractType::BuildingType && Given(ini, section, "Crew.EngineerChance");
	if (!group && !eva && !insignia && !technician && !engineer) {
		return;
	}
	TagKeys & keys = Tags[object];
	char value[0x40];
	if (group) {
		ini->ReadString(section, "GroupAs", "", value, sizeof(value));
		// Up to 30 characters.
		keys.GroupAs = Trimmed(value).substr(0, 30);
	}
	if (eva) {
		ini->ReadString(section, "EVA.Lost", "", value, sizeof(value));
		std::string const name = Trimmed(value);
		keys.EvaGiven = true;
		keys.Eva = Platform_Stricmp(name.c_str(), "none") == 0 ? std::string() : name;
	}
	if (insignia) {
		keys.ShowEnemy = ini->ReadBool(section, "Insignia.ShowEnemy", true) ? 1 : 0;
	}
	if (technician) {
		keys.TechnicianChance = ini->ReadInteger(section, "Crew.TechnicianChance", 0);
	}
	if (engineer) {
		keys.EngineerChance = ini->ReadInteger(section, "Crew.EngineerChance", 0);
	}
}

void Read_Tag_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	UseDeploy = ini->ReadBool("General", "TypeSelectUseDeploy", UseDeploy);
	EnemyInsignia = ini->ReadBool("General", "EnemyInsignia", EnemyInsignia);
}

char const * Group_Name(ObjectTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	if (In_Series()) {
		TagKeys const * const keys = Tags_Of(type);
		if (keys != nullptr && !keys->GroupAs.empty()) {
			return keys->GroupAs.c_str();
		}
	}
	return type->ID;
}

bool Group_Named(ObjectClass const * object, char const * name)
{
	if (!In_Series()) {
		return object->IsTypeNamed(name);
	}
	ObjectTypeClass const * const type = object->GetType();
	if (type == nullptr || name == nullptr) {
		return false;
	}
	return Platform_Stricmp(Group_Name(type), name) == 0;
}

bool Type_Select_Use_Deploy()
{
	return !In_Series() || UseDeploy;
}

bool Unit_Lost_Silent(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	if (type->DontScore || type->Insignificant) {
		return true;
	}
	TagKeys const * const keys = Tags_Of(type);
	return keys != nullptr && keys->EvaGiven && keys->Eva.empty();
}

char const * Unit_Lost_Eva(TechnoTypeClass const * type)
{
	if (In_Series()) {
		TagKeys const * const keys = Tags_Of(type);
		if (keys != nullptr && keys->EvaGiven && !keys->Eva.empty()) {
			return keys->Eva.c_str();
		}
	}
	return "EVA_UnitLost";
}

char const * Given_Lost_Eva(TechnoTypeClass const * type)
{
	if (!In_Series()) {
		return nullptr;
	}
	TagKeys const * const keys = Tags_Of(type);
	return keys != nullptr && keys->EvaGiven && !keys->Eva.empty() ? keys->Eva.c_str() : nullptr;
}

bool Insignia_Hidden(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->Owner == nullptr) {
		return false;
	}
	HouseClass * const player = HouseClass::CurrentPlayer;
	// Observers see every player's.
	if (player == nullptr || player == HouseClass::Observer || SessionClass::Instance.MultiplayerObserver != 0) {
		return false;
	}
	if (techno->Owner == player || player->IsAlliedWith(techno->Owner)) {
		return false;
	}
	TagKeys const * const keys = Tags_Of(techno->GetTechnoType());
	bool const shown = keys != nullptr && keys->ShowEnemy != -1 ? keys->ShowEnemy != 0 : EnemyInsignia;
	return !shown;
}

int Technician_Chance(TechnoClass const * techno)
{
	if (techno == nullptr) {
		return 0;
	}
	TagKeys const * const keys = Tags_Of(techno->GetTechnoType());
	if (keys != nullptr && keys->TechnicianChance != INT_MIN) {
		return keys->TechnicianChance;
	}
	// 15 for an armed building (gamemd's draw for anything armed), else 0.
	return techno->WhatAmI() == AbstractType::Building && techno->IsArmed() ? 15 : 0;
}

int Engineer_Chance(BuildingClass const * building)
{
	if (building == nullptr || building->Type == nullptr) {
		return 0;
	}
	TagKeys const * const keys = Tags_Of(building->Type);
	if (keys != nullptr && keys->EngineerChance != INT_MIN) {
		return keys->EngineerChance;
	}
	return building->Type->Factory == AbstractType::BuildingType ? 25 : 0;
}

InfantryTypeClass * Side_Engineer(int side)
{
	InfantryTypeClass * const own = Gamma1::Side_Engineer(side);
	return own != nullptr ? own : RulesClass::Instance->Engineer;
}

InfantryTypeClass * Side_Technician(int side)
{
	InfantryTypeClass * const own = Gamma1::Side_Technician(side);
	return own != nullptr ? own : RulesClass::Instance->Technician;
}

InfantryTypeClass * Building_Crew(BuildingClass const * building)
{
	int const side = building->Owner->SideIndex;
	// As gamemd: the engineer is drawn first, never for a captured
	// building.
	if (!building->HasBeenCaptured && Draws(Engineer_Chance(building))) {
		return Side_Engineer(side);
	}
	if (!building->GetTechnoType()->Crewed) {
		return nullptr;
	}
	if (building->Owner->Type->SideIndex == -1) {
		// gamemd's: a house whose type names no side, the Technician.
		return Side_Technician(side);
	}
	if (Draws(Technician_Chance(building))) {
		return Side_Technician(side);
	}
	if (InfantryTypeClass * const survivor = Gamma1::Survivor_Side(building)) {
		return survivor;
	}
	if (InfantryTypeClass * const crew = Gamma1::Crew(side)) {
		return crew;
	}
	RulesClass const * const rules = RulesClass::Instance;
	return side == 0 ? rules->AlliedCrew : side == 1 ? rules->SovietCrew : side == 2 ? rules->ThirdCrew : rules->Technician;
}

InfantryTypeClass * Technician_Instead(TechnoClass const * techno, InfantryTypeClass * crew)
{
	if (!In_Series() || techno == nullptr || techno->Owner == nullptr) {
		return crew;
	}
	if (Draws(Technician_Chance(techno))) {
		return Side_Technician(techno->Owner->SideIndex);
	}
	return crew;
}

void Reset_Tags()
{
	Tags.clear();
	UseDeploy = true;
	EnemyInsignia = true;
}

} // namespace Gamma5
} // namespace Library
