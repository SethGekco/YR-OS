#include "library/gamma6.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.7's Hunter Seeker
// (new/hunterseeker: [SpecialWeapons] HSBuilding=, [General]
// HunterSeeker*=, [VehicleType] HunterSeeker.*=, [TechnoType]
// HunterSeeker.Ignore=; new/superweapons/types/hunterseeker:
// Type=HunterSeeker, HunterSeeker.Buildings=, HunterSeeker.Type=,
// HunterSeeker.RandomOnly=; new/sidescountries/defaultside: [Side]
// HunterSeeker=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

char const * const FlightKeys[5] = {"HunterSeekerDetonateProximity", "HunterSeekerDescendProximity",
	"HunterSeekerAscentSpeed", "HunterSeekerDescentSpeed", "HunterSeekerEmergeSpeed"};
char const * const TypeKeys[5] = {"HunterSeeker.DetonateProximity", "HunterSeeker.DescendProximity",
	"HunterSeeker.AscentSpeed", "HunterSeeker.DescentSpeed", "HunterSeeker.EmergeSpeed"};

// [General] HunterSeeker*= (0 each: off).
int General[5] = {0, 0, 0, 0, 0};
// [SpecialWeapons] HSBuilding=, by name.
std::vector<std::string> Launchers;
// [Side] HunterSeeker=, by side index.
std::unordered_map<int, std::string> SideHunters;

// A type's HunterSeeker.*= (-1: not given) and HunterSeeker.Ignore=.
struct TypeKeysOf
{
	int Flight[5] = {-1, -1, -1, -1, -1};
	bool Ignore = false;
};
std::unordered_map<TechnoTypeClass const *, TypeKeysOf> Types;

// A Type=HunterSeeker weapon's keys.
struct SuperKeysOf
{
	bool HasBuildings = false;
	std::vector<std::string> Buildings;
	std::string Unit;
	bool RandomOnly = false;
};
std::unordered_map<SuperWeaponTypeClass const *, SuperKeysOf> Supers;

// The weapon each released hunter came from (its target rules).
std::unordered_map<TechnoClass const *, SuperWeaponTypeClass const *> Released;

// A comma list's names (blanks trimmed; "none" and empty pieces left out).
std::vector<std::string> Names(char * value)
{
	std::vector<std::string> names;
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
	return names;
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

SuperKeysOf const * Super_Keys(SuperWeaponTypeClass const * type)
{
	auto const found = type != nullptr ? Supers.find(type) : Supers.end();
	return found != Supers.end() ? &found->second : nullptr;
}

// Every target mask bit: SW.AffectsTarget='s default (all).
int const AllTargets = Gamma2::Target_Land | Gamma2::Target_Water | Gamma2::Target_Empty | Gamma2::Target_Infantry
	| Gamma2::Target_Units | Gamma2::Target_Buildings;

} // namespace

void Read_Hunter_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		for (int & value : General) {
			value = 0;
		}
		Launchers.clear();
		SideHunters.clear();
	}
	for (int i = 0; i < 5; ++i) {
		General[i] = ini->ReadInteger("General", FlightKeys[i], General[i]);
	}
	char value[0x200];
	if (ini->Exists("SpecialWeapons", "HSBuilding")) {
		ini->ReadString("SpecialWeapons", "HSBuilding", "", value, sizeof(value));
		Launchers = Names(value);
	}
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		SideClass const * const type = SideClass::Array.Items[side];
		if (type != nullptr && ini->Exists(type->ID, "HunterSeeker")) {
			ini->ReadString(type->ID, "HunterSeeker", "", value, sizeof(value));
			SideHunters[side] = Game_stricmp(value, "none") == 0 ? std::string() : std::string(value);
		}
	}
}

void Read_Hunter_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Types.erase(type);
	}
	char const * const section = type->ID;
	for (int i = 0; i < 5; ++i) {
		if (ini->Exists(section, TypeKeys[i])) {
			TypeKeysOf & keys = Types[type];
			keys.Flight[i] = ini->ReadInteger(section, TypeKeys[i], keys.Flight[i] < 0 ? 0 : keys.Flight[i]);
		}
	}
	if (ini->Exists(section, "HunterSeeker.Ignore")) {
		TypeKeysOf & keys = Types[type];
		keys.Ignore = ini->ReadBool(section, "HunterSeeker.Ignore", keys.Ignore);
	}
}

void Read_Hunter_Super(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Supers.erase(type);
	}
	char const * const section = type->ID;
	bool const buildings = ini->Exists(section, "HunterSeeker.Buildings");
	bool const unit = ini->Exists(section, "HunterSeeker.Type");
	bool const randomOnly = ini->Exists(section, "HunterSeeker.RandomOnly");
	if (!buildings && !unit && !randomOnly) {
		return;
	}
	SuperKeysOf & keys = Supers[type];
	char value[0x200];
	if (buildings) {
		ini->ReadString(section, "HunterSeeker.Buildings", "", value, sizeof(value));
		keys.HasBuildings = true;
		keys.Buildings = Names(value);
	}
	if (unit) {
		ini->ReadString(section, "HunterSeeker.Type", "", value, sizeof(value));
		keys.Unit = Game_stricmp(value, "none") == 0 ? std::string() : std::string(value);
	}
	keys.RandomOnly = ini->ReadBool(section, "HunterSeeker.RandomOnly", keys.RandomOnly);
}

bool Is_Hunter(TechnoTypeClass const * type)
{
	return In_Series() && type != nullptr && type->HunterSeeker;
}

int Hunter_Flight(TechnoTypeClass const * type, int which)
{
	int const index = which;
	if (!In_Series() || index < 0 || index >= 5) {
		return 0;
	}
	auto const found = type != nullptr ? Types.find(type) : Types.end();
	if (found != Types.end() && found->second.Flight[index] >= 0) {
		return found->second.Flight[index];
	}
	return General[index];
}

bool Hunter_Ignored(TechnoTypeClass const * type)
{
	auto const found = type != nullptr ? Types.find(type) : Types.end();
	return In_Series() && found != Types.end() && found->second.Ignore;
}

UnitTypeClass * Hunter_Type(SuperWeaponTypeClass const * weapon, HouseClass const * house)
{
	if (!In_Series() || house == nullptr) {
		return nullptr;
	}
	SuperKeysOf const * const keys = Super_Keys(weapon);
	std::string name;
	if (keys != nullptr && !keys->Unit.empty()) {
		name = keys->Unit;
	} else {
		auto const found = SideHunters.find(house->SideIndex);
		if (found != SideHunters.end()) {
			name = found->second;
		}
	}
	int const index = name.empty() ? -1 : UnitTypeClass::FindIndex(name.c_str());
	return index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
}

bool Hunter_Launcher(SuperWeaponTypeClass const * weapon, BuildingTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	SuperKeysOf const * const keys = Super_Keys(weapon);
	return Listed(keys != nullptr && keys->HasBuildings ? keys->Buildings : Launchers, type->ID);
}

TechnoClass * Hunter_Target(TechnoClass const * hunter, SuperWeaponTypeClass const * weapon, Randomizer & random)
{
	if (!In_Series() || hunter == nullptr || hunter->Owner == nullptr) {
		return nullptr;
	}
	HouseClass * const owner = hunter->Owner;
	SuperKeysOf const * const keys = Super_Keys(weapon);
	bool const randomOnly = keys != nullptr && keys->RandomOnly;
	// gamemd's: in a multiplayer game the computer hunts its chosen enemy
	// (when it has one); a human's hunter prefers the houses' own things
	// (not a MultiplayPassive house's). HunterSeeker.RandomOnly=yes: any.
	bool const multiplayer = SessionClass::Instance.GameMode != 0;
	bool const enemyOnly = !randomOnly && multiplayer && owner->EnemyHouseIndex != -1 && !owner->IsControlledByHuman();
	DynamicVectorClass<TechnoClass *> preferred;
	DynamicVectorClass<TechnoClass *> others;
	for (int index = TechnoClass::Array.Count - 1; index >= 0; --index) {
		TechnoClass * const techno = TechnoClass::Array.Items[index];
		if (techno == nullptr || techno == hunter || techno->Owner == nullptr) {
			continue;
		}
		if (enemyOnly && techno->Owner != HouseClass::ArrayItems[owner->EnemyHouseIndex]) {
			continue;
		}
		if (techno->Health <= 0 || techno->InLimbo || !techno->IsAlive) {
			continue;
		}
		// Gamma 9 (0.D): not an Iron-Curtained target, nor one being warped
		// out.
		if (Gamma9::Hunter_Skips(techno)) {
			continue;
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (type == nullptr || type->Invisible || !type->LegalTarget || Hunter_Ignored(type)) {
			continue;
		}
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0
			&& techno->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(techno)->Type->Harvester) {
			continue;
		}
		// SW.AffectsHouse= (enemies) and SW.AffectsTarget= (all).
		CoordStruct where;
		techno->GetCoords(&where);
		CellStruct const at{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(at);
		bool const water = cell != nullptr && cell->Land == LandType::Water;
		if (!Gamma2::Affects(weapon, owner, techno, water, Gamma2::Affects_Enemies, AllTargets)) {
			continue;
		}
		AbstractType const kind = techno->WhatAmI();
		bool const first = !randomOnly && multiplayer && owner->IsControlledByHuman()
			&& !techno->Owner->Type->MultiplayPassive
			&& (kind == AbstractType::Unit || kind == AbstractType::Building || kind == AbstractType::Infantry
				|| kind == AbstractType::Aircraft);
		(first ? preferred : others).AddItem(techno);
	}
	if (preferred.Count > 0) {
		return preferred.Items[random.RandomRanged(0, preferred.Count - 1)];
	}
	if (others.Count > 0) {
		return others.Items[random.RandomRanged(0, others.Count - 1)];
	}
	return nullptr;
}

namespace {

// One hunter of `type` out by `site`, on the nearest cell it can stand in
// (as a building puts out a unit), after its target; none when it cannot.
UnitClass * Release_Hunter(SuperClass * super, UnitTypeClass * type, BuildingClass * site, Randomizer & random)
{
	ObjectClass * const object = type->CreateObject(super->Owner);
	if (object == nullptr) {
		return nullptr;
	}
	UnitClass * const unit = static_cast<UnitClass *>(object);
	CoordStruct centre;
	site->GetCoords(&centre);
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
	// Gamma 12 (Ares 3.0): a Harvester=yes one harvests.
	if (Gamma12::Release_Harvester(unit)) {
		return unit;
	}
	Released[unit] = super->Type;
	if (TechnoClass * const target = Hunter_Target(unit, super->Type, random)) {
		unit->SetTarget(target);
		unit->QueueMission(Mission::Attack, false);
		unit->NextMission();
	}
	return unit;
}

} // namespace

UnitClass * Launch_Hunter_Seeker(SuperClass * super, CellStruct const & cell)
{
	(void)cell;
	if (!In_Series() || super == nullptr || super->Owner == nullptr || ScenarioClass::Instance == nullptr) {
		return nullptr;
	}
	char const * const line = Gamma1::Announce_Line("EVA_HunterSeekerLaunched");
	if (HouseClass::MuteSWLaunches == 0) {
		VoxClass::Play(line, -1, -1);
	}
	HouseClass * const house = super->Owner;
	UnitTypeClass * const type = Hunter_Type(super->Type, house);
	if (type == nullptr) {
		return nullptr;
	}
	// One of the house's launch sites, by the scenario's generator; none:
	// the weapon discharges without a hunter. Gamma 7 (Ares 0.9):
	// SW.MaxCount= of them (1; negative: every one), each drawn among
	// those left, one hunter each.
	std::vector<BuildingClass *> sites;
	for (int index = 0; index < house->Buildings.Count; ++index) {
		BuildingClass * const building = house->Buildings.Items[index];
		if (!building->InLimbo && Hunter_Launcher(super->Type, building->Type)) {
			sites.push_back(building);
		}
	}
	int const most = Gamma7::Hunter_Count(super->Type);
	int launches = static_cast<int>(sites.size());
	if (most >= 0 && most < launches) {
		launches = most;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	UnitClass * first = nullptr;
	for (int launch = 0; launch < launches; ++launch) {
		int const pick = random.RandomRanged(0, static_cast<int>(sites.size()) - 1);
		BuildingClass * const site = sites[static_cast<std::size_t>(pick)];
		sites.erase(sites.begin() + pick);
		UnitClass * const unit = Release_Hunter(super, type, site, random);
		if (first == nullptr) {
			first = unit;
		}
	}
	return first;
}

bool Hunter_Update(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || !unit->Type->HunterSeeker || !unit->IsOnMap
		|| unit->InLimbo || unit->Health <= 0) {
		return false;
	}
	// Gamma 12 (Ares 3.0): a harvester is left to its work.
	if (Gamma12::Hunter_Harvests(unit->Type)) {
		return false;
	}
	if (unit->Target != nullptr && ScenarioClass::Instance != nullptr
		&& Gamma9::Hunter_Skips(AbstractClass::AsTechno(unit->Target))) {
		// Gamma 9 (0.D): an Iron-Curtained target, or one being warped out,
		// turns into another in flight (kept when there is none).
		auto const found = Released.find(unit);
		SuperWeaponTypeClass const * const weapon = found != Released.end() ? found->second : nullptr;
		if (TechnoClass * const other = Hunter_Target(unit, weapon, ScenarioClass::Instance->Random)) {
			unit->SetTarget(other);
			unit->QueueMission(Mission::Attack, false);
			unit->NextMission();
		}
	}
	if (unit->Target == nullptr && ScenarioClass::Instance != nullptr) {
		// Its target gone: another by the same rules; none, it destroys
		// itself (as a Suicide weapon kills its firer).
		auto const found = Released.find(unit);
		SuperWeaponTypeClass const * const weapon = found != Released.end() ? found->second : nullptr;
		TechnoClass * const next = Hunter_Target(unit, weapon, ScenarioClass::Instance->Random);
		if (next == nullptr) {
			int damage = unit->Type->Strength;
			unit->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
			return true;
		}
		unit->SetTarget(next);
		unit->QueueMission(Mission::Attack, false);
		unit->NextMission();
	}
	if (unit->Target == nullptr) {
		return false;
	}
	WeaponStruct * const slot = unit->GetWeapon(0);
	bool const armed = slot != nullptr && slot->WeaponType != nullptr;
	bool const suicide = armed && slot->WeaponType->Suicide;
	if (suicide && unit->IsCloseEnough(unit->Target, 0)) {
		unit->Fire(unit->Target, 0);
		return true;
	}
	// Within HunterSeeker.DetonateProximity= of its target (the distance in
	// three dimensions) it detonates: its Primary at the target, then
	// destroyed (a Suicide weapon has destroyed it already).
	int const proximity = Hunter_Flight(unit->Type, HunterDetonate);
	if (proximity > 0 && unit->DistanceFrom3D(unit->Target) < proximity) {
		if (armed) {
			unit->Fire(unit->Target, 0);
		}
		if (!suicide && unit->Health > 0) {
			int damage = unit->Type->Strength;
			unit->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
		}
		return true;
	}
	return false;
}

int Hunter_Flight_Level(TechnoTypeClass const * type, int level, int distance, bool gliding)
{
	if (!Is_Hunter(type) || level == 0 || !gliding) {
		return level;
	}
	int const proximity = Hunter_Flight(type, HunterDescend);
	if (proximity <= 0) {
		return level;
	}
	int const full = type->GetFlightLevel();
	if (distance >= 0 && distance < proximity) {
		long long const lowered = static_cast<long long>(full) * distance / proximity;
		return lowered < 1 ? 1 : static_cast<int>(lowered);
	}
	return level < full ? full : level;
}

int Hunter_Climb(TechnoTypeClass const * type, int wanted, int climb, bool emerging)
{
	if (!Is_Hunter(type)) {
		return climb;
	}
	int const speed = Hunter_Flight(type, emerging ? HunterEmerge : HunterAscent);
	if (speed <= 0) {
		return climb;
	}
	return wanted < speed ? wanted : speed;
}

int Hunter_Descent(TechnoTypeClass const * type, int wanted, int drop)
{
	if (!Is_Hunter(type) || wanted <= 0) {
		return drop;
	}
	int const speed = Hunter_Flight(type, HunterDescent);
	if (speed <= 0) {
		return drop;
	}
	return wanted < speed ? wanted : speed;
}

char const * Kind_Ready_Text(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && Gamma1::New_Kind(type) == 5 ? "TXT_RELEASE" : nullptr;
}

void Forget_Hunter(TechnoClass const * techno)
{
	if (!Released.empty()) {
		Released.erase(techno);
	}
}

void Reset_Hunter()
{
	for (int & value : General) {
		value = 0;
	}
	Launchers.clear();
	SideHunters.clear();
	Types.clear();
	Supers.clear();
	Released.clear();
}

} // namespace Gamma6
} // namespace Library
