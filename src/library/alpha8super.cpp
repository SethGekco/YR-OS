#include "library/alpha8.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/beta1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 8's superweapons
// (RockPatch_Docs_Using_the_new_EMPulse_SW.htm,
// RockPatch_Docs_Using_the_new_Upgrade_SW.htm,
// RockPatch_Docs_Using_the_HunterSeeker_SW.htm; alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

enum class Kind : int {
	None,
	EMPulse,
	Upgrade,
	HunterSeeker,
};

// A superweapon type's keys, by its ID.
struct SuperKeys
{
	char ID[0x18 + 1];
	Kind Clone;
	int NoAction;
	unsigned Upgrades;
	int Radius;
	double Value;
	AnimTypeClass * Anim;
};
DynamicVectorClass<SuperKeys *> Supers;

// [General] HSBuildings=, by name (looked up when a hunter is released).
struct HunterBuilding
{
	char Name[0x18 + 1];
};
DynamicVectorClass<HunterBuilding *> HunterBuildings;

void Forget_Hunter_Buildings()
{
	for (int index = 0; index < HunterBuildings.Count; ++index) {
		delete HunterBuildings.Items[index];
	}
	HunterBuildings.Clear();
}

bool Is_Hunter_Building(BuildingTypeClass const * type)
{
	for (int index = 0; index < HunterBuildings.Count; ++index) {
		if (Platform_Stricmp(HunterBuildings.Items[index]->Name, type->ID) == 0) {
			return true;
		}
	}
	return false;
}

SuperKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index]->ID, id) == 0) {
			return Supers.Items[index];
		}
	}
	return nullptr;
}

SuperKeys * Keys_Made(char const * id)
{
	SuperKeys * keys = Keys_Of(id);
	if (keys == nullptr) {
		keys = new SuperKeys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, id, sizeof(keys->ID) - 1);
		keys->Clone = Kind::None;
		keys->NoAction = 0;
		keys->Upgrades = 0;
		keys->Radius = 0;
		keys->Value = 1.0;
		keys->Anim = nullptr;
		Supers.AddItem(keys);
	}
	return keys;
}

SuperKeys const * Clone_Of(SuperWeaponTypeClass const * type, Kind kind)
{
	if (Supers.Count == 0 || type == nullptr || !In_Series()) {
		return nullptr;
	}
	SuperKeys const * const keys = Keys_Of(type->ID);
	return keys != nullptr && keys->Clone == kind ? keys : nullptr;
}

// UpgradeType= names, a bit each (the help's table order).
char const * const UpgradeNames[Upgrade_Count] = {"ARMOR", "SPEED", "CLOAK", "FIREPOWER", "VETERAN", "HEAL"};

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	int end = static_cast<int>(std::strlen(text)) - 1;
	while (end >= 0 && (text[end] == ' ' || text[end] == '\t')) {
		text[end--] = '\0';
	}
	return text;
}

// How far `object` is from `centre`, in whole leptons (as the crates
// measure: the square root of the summed squares, truncated).
int Distance_From(CoordStruct const & centre, ObjectClass const * object)
{
	CoordStruct at;
	object->GetCoords(&at);
	double const dx = static_cast<double>(centre.X - at.X);
	double const dy = static_cast<double>(centre.Y - at.Y);
	double const dz = static_cast<double>(centre.Z - at.Z);
	return FPU::Ftol(std::sqrt(dx * dx + dy * dy + dz * dz));
}

CoordStruct Cell_Floor(CellStruct const & cell)
{
	CoordStruct where = {cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	where.Z = MapClass::Instance.GetZPos(where);
	return where;
}

} // namespace

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		Kind kind = Kind::None;
		if (Platform_Stricmp(value, "EMPulse") == 0) {
			kind = Kind::EMPulse;
		} else if (Platform_Stricmp(value, "Upgrade") == 0) {
			kind = Kind::Upgrade;
		} else if (Platform_Stricmp(value, "HunterSeeker") == 0) {
			kind = Kind::HunterSeeker;
		}
		SuperKeys * const keys = Keys_Of(section);
		if (kind != Kind::None || keys != nullptr) {
			Keys_Made(section)->Clone = kind;
		}
	}
	if (ini->ReadString(section, "NoAction", "", value, sizeof(value)) != 0) {
		Keys_Made(section)->NoAction = static_cast<CCINIClass *>(ini)->ReadSWAction(section, "NoAction", 0);
	}
	if (ini->ReadString(section, "UpgradeType", "", value, sizeof(value)) != 0) {
		unsigned upgrades = 0;
		char * token = std::strtok(value, ",");
		while (token != nullptr) {
			char * const name = Trim(token);
			for (int index = 0; index < Upgrade_Count; ++index) {
				if (Platform_Stricmp(name, UpgradeNames[index]) == 0) {
					upgrades |= 1u << index;
				}
			}
			token = std::strtok(nullptr, ",");
		}
		Keys_Made(section)->Upgrades = upgrades;
	}
	if (ini->ReadString(section, "UpgradeRadius", "", value, sizeof(value)) != 0) {
		Keys_Made(section)->Radius = ini->ReadInteger(section, "UpgradeRadius", 0);
	}
	if (ini->ReadString(section, "UpgradeValue", "", value, sizeof(value)) != 0) {
		SuperKeys * const keys = Keys_Made(section);
		keys->Value = ini->ReadDouble(section, "UpgradeValue", keys->Value);
	}
	if (ini->ReadString(section, "Animation", "", value, sizeof(value)) != 0) {
		SuperKeys * const keys = Keys_Of(section);
		if (keys != nullptr && keys->Clone == Kind::Upgrade) {
			keys->Anim = AnimTypeClass::FindOrAllocate(value);
		}
	}
}

bool Is_EMPulse_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Kind::EMPulse) != nullptr;
}

bool Is_Upgrade_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Kind::Upgrade) != nullptr;
}

bool Is_Hunter_Seeker_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Kind::HunterSeeker) != nullptr;
}

AnimTypeClass * Upgrade_Animation(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Kind::Upgrade);
	return keys != nullptr ? keys->Anim : nullptr;
}

BuildingClass * EMPulse_Cannon(HouseClass const * house, SuperWeaponTypeClass const * type, CellStruct const & cell)
{
	if (!Is_EMPulse_Clone(type) || house == nullptr) {
		return nullptr;
	}
	int const self = type->ArrayIndex;
	CellClass * const target = MapClass::Instance.GetCellAt(cell);
	for (int index = 0; index < house->Buildings.Count; ++index) {
		BuildingClass * const building = house->Buildings.Items[index];
		BuildingTypeClass const * const kind = building->Type;
		if (building->InLimbo || !kind->EMPulseCannon || (kind->SuperWeapon != self && kind->SuperWeapon2 != self)) {
			continue;
		}
		// NPatch 1.00: "Range limit logic works ONLY with human players,
		// AI players are ignoring any range limitations."
		if (Beta1::In_Series() && !house->IsControlledByHuman()) {
			return building;
		}
		// Its Primary's reach, measured as the building measures it.
		if (building->IsCloseEnough(target, 0)) {
			return building;
		}
	}
	return nullptr;
}

int EMPulse_Action(SuperWeaponTypeClass const * type, CellStruct const & cell, int action)
{
	SuperKeys const * const keys = Clone_Of(type, Kind::EMPulse);
	if (keys == nullptr || keys->NoAction == 0 || EMPulse_Cannon(HouseClass::CurrentPlayer, type, cell) != nullptr) {
		return action;
	}
	return keys->NoAction;
}

int Upgrade(SuperWeaponTypeClass const * type, CellStruct const & cell)
{
	SuperKeys const * const keys = Clone_Of(type, Kind::Upgrade);
	if (keys == nullptr) {
		return 0;
	}
	CoordStruct const centre = Cell_Floor(cell);
	int const reach = keys->Radius * 256;
	double const value = keys->Value;
	int upgraded = 0;
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass * const techno = TechnoClass::Array.Items[index];
		if (techno == nullptr || !techno->IsOnMap || techno->InLimbo || techno->Health <= 0
			|| Distance_From(centre, techno) > reach) {
			continue;
		}
		++upgraded;
		bool const foot = (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
		if ((keys->Upgrades & (1u << Upgrade_Armor)) != 0) {
			techno->ArmorMultiplier = FPU::Chop_Multiply(techno->ArmorMultiplier, value);
		}
		if ((keys->Upgrades & (1u << Upgrade_Speed)) != 0 && foot && techno->WhatAmI() != AbstractType::Aircraft) {
			FootClass * const mover = static_cast<FootClass *>(techno);
			mover->SpeedMultiplier = FPU::Chop_Multiply(mover->SpeedMultiplier, value);
		}
		if ((keys->Upgrades & (1u << Upgrade_Cloak)) != 0) {
			techno->Cloakable = value == 1.0;
		}
		if ((keys->Upgrades & (1u << Upgrade_Firepower)) != 0) {
			techno->FirepowerMultiplier = FPU::Chop_Multiply(techno->FirepowerMultiplier, value);
		}
		if ((keys->Upgrades & (1u << Upgrade_Veteran)) != 0 && techno->GetTechnoType()->Trainable && 0.0 < value) {
			// A rank per whole step of the value, as the veteran crate.
			int step = 0;
			do {
				VeterancyStruct & rank = techno->Veterancy;
				if (rank.IsVeteran()) {
					rank.SetElite(true);
				}
				if (rank.IsRookie()) {
					rank.SetVeteran(true);
				}
				if (rank.IsNegative()) {
					rank.Reset();
				}
				++step;
			} while (static_cast<double>(step) < value);
		}
		if ((keys->Upgrades & (1u << Upgrade_Heal)) != 0) {
			int const strength = techno->GetTechnoType()->Strength;
			int const missing = strength - techno->Health;
			if (missing > 0) {
				int health = techno->Health + FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(missing), value));
				if (health > strength) {
					health = strength;
				}
				if (health > 0) {
					techno->Health = health;
				}
			}
		}
	}
	return upgraded;
}

void Read_Hunter_Seeker_Buildings(INIClass * ini)
{
	char value[0x200];
	if (ini->ReadString("General", "HSBuildings", "", value, sizeof(value)) == 0) {
		return;
	}
	Forget_Hunter_Buildings();
	char * token = std::strtok(value, ",");
	while (token != nullptr) {
		char * const name = Trim(token);
		if (*name != '\0') {
			HunterBuilding * const building = new HunterBuilding;
			std::memset(building->Name, 0, sizeof(building->Name));
			std::strncpy(building->Name, name, sizeof(building->Name) - 1);
			HunterBuildings.AddItem(building);
		}
		token = std::strtok(nullptr, ",");
	}
}

UnitClass * Release_Hunter_Seeker(HouseClass * house)
{
	if (house == nullptr || !In_Series()) {
		return nullptr;
	}
	char const * const name = Hunter_Name(house->SideIndex);
	int const typeIndex = name[0] != '\0' ? UnitTypeClass::FindIndex(name) : -1;
	if (typeIndex == -1) {
		return nullptr;
	}
	UnitTypeClass * const type = UnitTypeClass::Array.Items[typeIndex];
	int count = 0;
	for (int index = 0; index < house->Buildings.Count; ++index) {
		BuildingClass const * const building = house->Buildings.Items[index];
		if (!building->InLimbo && Is_Hunter_Building(building->Type)) {
			++count;
		}
	}
	if (count == 0) {
		return nullptr;
	}
	// One of them, by the scenario's generator.
	int pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
	BuildingClass * base = nullptr;
	for (int index = 0; index < house->Buildings.Count; ++index) {
		BuildingClass * const building = house->Buildings.Items[index];
		if (!building->InLimbo && Is_Hunter_Building(building->Type) && pick-- == 0) {
			base = building;
			break;
		}
	}
	ObjectClass * const object = type->CreateObject(house);
	if (object == nullptr) {
		return nullptr;
	}
	UnitClass * const unit = static_cast<UnitClass *>(object);
	// The nearest cell it can stand in, as a building puts out a unit.
	CoordStruct centre;
	base->GetCoords(&centre);
	CellStruct const from{static_cast<short>(centre.X / 256), static_cast<short>(centre.Y / 256)};
	CellStruct const anywhere{0, 0};
	CellStruct spot{0, 0};
	MapClass::Instance.NearByLocation(spot, from, type->SpeedType, -1, MovementZone::Normal, false, 1, 1, false, false,
		false, true, anywhere, false, false);
	CoordStruct const there{spot.X * 256 + 128, spot.Y * 256 + 128, 0};
	if ((spot.X == 0 && spot.Y == 0) || !unit->Unlimbo(there, DirType::North)) {
		delete unit;
		return nullptr;
	}
	if (Beta1::In_Series() && !type->HunterSeeker) {
		// NPatch 1.00: "You can also specify unit without HunterSeeker=yes
		// ... - unit will be created near building and have guard
		// mission."
		unit->QueueMission(Mission::Guard, false);
		unit->NextMission();
		return unit;
	}
	// Its target as gamemd's fly locomotor picks a hunter seeker's (an
	// object of a house not allied, at random), and after it.
	if (unit->Locomotor != nullptr) {
		unit->Locomotor->Acquire_Hunter_Seeker_Target();
	}
	if (unit->Target != nullptr) {
		unit->QueueMission(Mission::Attack, false);
		unit->NextMission();
	}
	return unit;
}

bool Hunter_Seeker_Update(UnitClass * unit)
{
	if (!In_Series() || unit->Type == nullptr || !unit->Type->HunterSeeker || !unit->IsOnMap || unit->InLimbo
		|| unit->Health <= 0) {
		return false;
	}
	if (unit->Target == nullptr) {
		// No target (or its target gone): it destroys itself, as a
		// Suicide weapon kills its firer.
		int damage = unit->Type->Strength;
		unit->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
		return true;
	}
	WeaponStruct * const slot = unit->GetWeapon(0);
	bool const armed = slot != nullptr && slot->WeaponType != nullptr;
	bool const suicide = armed && slot->WeaponType->Suicide;
	if (suicide && unit->IsCloseEnough(unit->Target, 0)) {
		unit->Fire(unit->Target, 0);
		return true;
	}
	// NPatch 1.00: no Suicide= weapon needed; within
	// HunterSeekerDetonateProximity of its target (the distance in three
	// dimensions, as the engine measures it) the hunter detonates: its
	// Primary fired at the target, then destroyed (its DeathWeapon= and
	// Explosion= with it; a Suicide weapon has destroyed it already).
	if (Beta1::Detonates(unit->DistanceFrom3D(unit->Target))) {
		if (armed) {
			unit->Fire(unit->Target, 0);
		}
		if (!suicide) {
			int damage = unit->Type->Strength;
			unit->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
		}
		return true;
	}
	return false;
}

void Reset_Supers()
{
	for (int index = 0; index < Supers.Count; ++index) {
		delete Supers.Items[index];
	}
	Supers.Clear();
	Forget_Hunter_Buildings();
}

} // namespace Alpha8
} // namespace Library
