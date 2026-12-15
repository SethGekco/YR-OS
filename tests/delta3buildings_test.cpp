// Library Delta 3 (Phobos 0.3), batch d-6b: buildings (delta3buildings.cpp,
// delta1.cpp). PowerPlantEnhancer.* through BuildingClass::GetPowerOutput
// and the power rechecks; Powered.KillSpawns= with a spawn manager of
// recorders; Storage.TiberiumIndex=; ForbidParallelAIQueues.*; the 0.3
// names of PowersUp.Owner=. The hooks in BuildingClass's factory update
// and Ares's storage are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

void Read(std::initializer_list<Library::Id> ids, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_General(&ini);
}

FakeBuilding & Building(BuildingTypeClass & type, HouseClass & house)
{
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &type;
	building.Owner = &house;
	building.IsAlive = true;
	building.InLimbo = false;
	building.Health = type.Strength;
	building.HasPower = true;
	house.Buildings.AddItem(&building);
	return building;
}

void TestEnhancer()
{
	BuildingTypeClass & plant = *new BuildingTypeClass("D3BPLANT"); // kept
	plant.Strength = 1000;
	plant.Power = 100;
	BuildingTypeClass & booster = *new BuildingTypeClass("D3BBOOST"); // kept
	booster.Strength = 500;
	BuildingTypeClass & other = *new BuildingTypeClass("D3BOTHER"); // kept
	other.Strength = 1000;
	other.Power = 100;
	CCINIClass ini;
	ini.WriteString("D3BBOOST", "PowerPlantEnhancer.PowerPlants", "D3BPLANT");
	ini.WriteString("D3BBOOST", "PowerPlantEnhancer.Amount", "10");
	ini.WriteString("D3BBOOST", "PowerPlantEnhancer.Factor", "1.5");
	auto const types = {static_cast<TechnoTypeClass *>(&plant), static_cast<TechnoTypeClass *>(&booster),
		static_cast<TechnoTypeClass *>(&other)};

	HouseClass & house = *new HouseClass; // kept
	FakeBuilding & generator = Building(plant, house);
	FakeBuilding & spare = Building(other, house);
	FakeBuilding & first = Building(booster, house);

	Read({Library::Id::Delta2}, ini, types);
	CheckIs("Delta2: gamemd's output", generator.BuildingClass::GetPowerOutput(), 100);

	Read({Library::Id::Delta3}, ini, types);
	CheckIs("one enhancer: 100 x 1.5 + 10", generator.BuildingClass::GetPowerOutput(), 160);
	CheckIs("a plant not listed: as it was", spare.BuildingClass::GetPowerOutput(), 100);
	FakeBuilding & second = Building(booster, house);
	CheckIs("two: 100 x 1.5 x 1.5 + 20", generator.BuildingClass::GetPowerOutput(), 245);
	second.EMPLockRemaining = 50;
	CheckIs("0.3.0.1: one under EMP enhances nothing", generator.BuildingClass::GetPowerOutput(), 160);
	second.EMPLockRemaining = 0;
	second.InLimbo = true;
	CheckIs("one in limbo enhances nothing", generator.BuildingClass::GetPowerOutput(), 160);
	generator.Health = 500;
	CheckIs("the health scaling after it", generator.BuildingClass::GetPowerOutput(), 80);
	generator.Health = 1000;
	CheckIs("a drain is not enhanced", Library::Delta3::Enhanced_Power(&generator, -50), -50);

	// The power is counted again when an enhancer starts, stops, or goes.
	house.RecheckPower = false;
	Library::Delta3::Watch_Enhancer(&first);
	Check("a new enhancer: power counted", house.RecheckPower);
	house.RecheckPower = false;
	Library::Delta3::Watch_Enhancer(&first);
	Check("unchanged: not again", !house.RecheckPower);
	first.EMPLockRemaining = 20;
	Library::Delta3::Watch_Enhancer(&first);
	Check("under EMP: counted", house.RecheckPower);
	house.RecheckPower = false;
	Library::Delta3::Watch_Enhancer(&generator);
	Check("not an enhancer: nothing", !house.RecheckPower);
	first.EMPLockRemaining = 0;
	Library::Delta3::Watch_Enhancer(&first);
	house.RecheckPower = false;
	Library::Delta3::Forget_Enhancer(&first);
	Check("gone: counted", house.RecheckPower);

	Library::Clear();
	for (FakeBuilding * building : {&generator, &spare, &first, &second}) {
		building->InLimbo = true;
	}
	house.Buildings.Clear();
}

struct Plane : FakeAircraft
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		LastDamage = *damage;
		LastWarhead = warhead;
		return DamageState::NowDead;
	}
	int LastDamage = 0;
	WarheadTypeClass * LastWarhead = nullptr;
};

void TestKillSpawns()
{
	BuildingTypeClass & carrier = *new BuildingTypeClass("D3BCARRIER"); // kept
	carrier.Strength = 1000;
	carrier.Powered = true;
	BuildingTypeClass & plain = *new BuildingTypeClass("D3BPLAIN"); // kept
	plain.Strength = 1000;
	plain.Powered = true;
	CCINIClass ini;
	ini.WriteString("D3BCARRIER", "Powered.KillSpawns", "yes");
	auto const types = {static_cast<TechnoTypeClass *>(&carrier), static_cast<TechnoTypeClass *>(&plain)};
	HouseClass & house = *new HouseClass; // kept
	FakeBuilding & deck = Building(carrier, house);
	FakeBuilding & quiet = Building(plain, house);

	auto spawns = [](FakeBuilding & base, Plane * aloft, Plane * docked) {
		SpawnManagerClass * const manager = new SpawnManagerClass{}; // kept
		SpawnControl * const up = new SpawnControl{}; // kept
		up->Unit = aloft;
		up->Status = SpawnControl::Attacking;
		SpawnControl * const down = new SpawnControl{}; // kept
		down->Unit = docked;
		down->Status = SpawnControl::Idle;
		manager->SpawnedNodes.AddItem(up);
		manager->SpawnedNodes.AddItem(down);
		manager->Target = &base; // any target
		base.SpawnManager = manager;
		return manager;
	};
	Plane & flying = *new Plane; // kept
	Plane & parked = *new Plane; // kept
	Plane & other = *new Plane; // kept
	for (Plane * plane : {&flying, &parked, &other}) {
		plane->IsAlive = true;
		plane->Health = 200;
	}
	SpawnManagerClass * const manager = spawns(deck, &flying, &parked);
	SpawnManagerClass * const calm = spawns(quiet, &other, nullptr);

	Read({Library::Id::Delta3}, ini, types);
	Library::Delta3::Low_Power_Spawns(&deck);
	Check("powered: nothing", manager->Target != nullptr && flying.LastWarhead == nullptr);
	deck.HasPower = false;
	quiet.HasPower = false;
	Library::Delta3::Low_Power_Spawns(&deck);
	Check("no power: the target given up", manager->Target == nullptr);
	Check("the spawn in flight dies (C4)", flying.LastDamage == 200
		&& flying.LastWarhead == RulesClass::Instance->C4Warhead);
	Check("the docked one is left", parked.LastWarhead == nullptr);
	Library::Delta3::Low_Power_Spawns(&quiet);
	Check("no Powered.KillSpawns=: nothing", calm->Target != nullptr && other.LastWarhead == nullptr);

	Library::Clear();
	deck.SpawnManager = nullptr;
	quiet.SpawnManager = nullptr;
	deck.InLimbo = true;
	quiet.InLimbo = true;
	house.Buildings.Clear();
}

void TestGeneral()
{
	TiberiumClass ore;
	TiberiumClass gems;
	TiberiumClass * items[2] = {&ore, &gems};
	TiberiumClass::Array.Items = items;
	TiberiumClass::Array.Count = 2;
	CCINIClass ini;
	ini.WriteString("General", "Storage.TiberiumIndex", "1");
	ini.WriteString("GlobalControls", "ForbidParallelAIQueues.Vehicle", "yes");

	BuildingTypeClass & yard = *new BuildingTypeClass("D3BYARD"); // kept
	yard.Strength = 1000;
	yard.Factory = AbstractType::UnitType;
	BuildingTypeClass & dock = *new BuildingTypeClass("D3BDOCK"); // kept
	dock.Strength = 1000;
	dock.Factory = AbstractType::UnitType;
	dock.Naval = true;
	BuildingTypeClass & barracks = *new BuildingTypeClass("D3BBARRACKS"); // kept
	barracks.Strength = 1000;
	barracks.Factory = AbstractType::InfantryType;
	HouseClass & house = *new HouseClass; // kept
	FakeBuilding & idle = Building(yard, house);
	FakeBuilding & busy = Building(yard, house);
	FakeBuilding & docks = Building(dock, house);
	FakeBuilding & docks2 = Building(dock, house);
	FakeBuilding & camp = Building(barracks, house);
	FakeBuilding & camp2 = Building(barracks, house);
	FactoryClass * const working = reinterpret_cast<FactoryClass *>(&house); // only compared with null
	busy.Factory = working;
	docks2.Factory = working;
	camp2.Factory = working;

	Read({Library::Id::Delta2}, ini, {});
	CheckIs("Delta2: no storage index", Library::Delta3::Storage_Index(), -1);
	Check("Delta2: parallel", !Library::Delta3::Parallel_Forbidden(&idle));

	Read({Library::Id::Gamma12, Library::Id::Delta3}, ini, {});
	CheckIs("Storage.TiberiumIndex=1", Library::Delta3::Storage_Index(), 1);
	Check("ForbidParallelAIQueues.Vehicle=yes: waits", Library::Delta3::Parallel_Forbidden(&idle));
	Check("the naval yard is Navy: not forbidden", !Library::Delta3::Parallel_Forbidden(&docks));
	Check("infantry: not forbidden", !Library::Delta3::Parallel_Forbidden(&camp));
	busy.Factory = nullptr;
	Check("no other producing: goes on", !Library::Delta3::Parallel_Forbidden(&idle));
	busy.Factory = working;
	TiberiumClass::Array.Count = 1;
	CheckIs("an index past the list: none", Library::Delta3::Storage_Index(), -1);
	TiberiumClass::Array.Count = 2;

	// Delta 4: [TechnoType] ForbidParallelAIQueues=yes, for that type
	// only.
	CCINIClass plain;
	UnitTypeClass & lone = *new UnitTypeClass("D4PLONE"); // kept
	UnitTypeClass & many = *new UnitTypeClass("D4PMANY"); // kept
	CCINIClass types;
	types.WriteString("D4PLONE", "ForbidParallelAIQueues", "yes");
	Read({Library::Id::Delta3}, plain, {});
	Library::Delta4::Read_Parallel_Keys(&lone, &types);
	Check("Delta3: a type's ForbidParallelAIQueues= not read", !Library::Delta4::Parallel_Type_Forbidden(&idle, &lone));
	Read({Library::Id::Delta4}, plain, {&lone});
	Library::Read_Techno_Type(&lone, &types);
	Check("Delta4 without the kind's key: parallel", !Library::Delta3::Parallel_Forbidden(&idle));
	Check("Delta4 ForbidParallelAIQueues=yes: the type waits", Library::Delta4::Parallel_Type_Forbidden(&idle, &lone));
	Check("Delta4: another type goes on", !Library::Delta4::Parallel_Type_Forbidden(&idle, &many));
	busy.Factory = nullptr;
	Check("Delta4: no other producing: goes on", !Library::Delta4::Parallel_Type_Forbidden(&idle, &lone));
	busy.Factory = working;

	Library::Clear();
	for (FakeBuilding * building : {&idle, &busy, &docks, &docks2, &camp, &camp2}) {
		building->Factory = nullptr;
		building->InLimbo = true;
	}
	house.Buildings.Clear();
	TiberiumClass::Array.Items = nullptr;
	TiberiumClass::Array.Count = 0;
}

void TestUpgradeOwner()
{
	BuildingTypeClass & team = *new BuildingTypeClass("D3BTEAM"); // kept
	BuildingTypeClass & all = *new BuildingTypeClass("D3BALL"); // kept
	BuildingTypeClass & old = *new BuildingTypeClass("D3BOLD"); // kept
	CCINIClass ini;
	ini.WriteString("D3BTEAM", "PowersUp.Owner", "team");
	ini.WriteString("D3BALL", "PowersUp.Owner", "all");
	ini.WriteString("D3BOLD", "PowersUp.Owner", "Self, Enemy");
	auto const types = {static_cast<TechnoTypeClass *>(&team), static_cast<TechnoTypeClass *>(&all),
		static_cast<TechnoTypeClass *>(&old)};
	HouseTypeClass & land = *new HouseTypeClass("D3BLAND"); // kept
	HouseClass & own = *new HouseClass; // kept
	HouseClass & friendly = *new HouseClass; // kept
	HouseClass & enemy = *new HouseClass; // kept
	own.Type = friendly.Type = enemy.Type = &land;
	own.ArrayIndex = 0;
	friendly.ArrayIndex = 1;
	enemy.ArrayIndex = 2;
	own.Allies = 1u << 1;
	friendly.Allies = 1u;

	Read({Library::Id::Delta2}, ini, types);
	Check("Delta2: 'team' unknown (none allowed)", !Library::Delta1::Upgrade_Owner(&team, &own, &own));
	Check("Delta2: 0.1's names", Library::Delta1::Upgrade_Owner(&old, &own, &enemy));

	Read({Library::Id::Delta3}, ini, types);
	Check("team: its own", Library::Delta1::Upgrade_Owner(&team, &own, &own));
	Check("team: an ally's", Library::Delta1::Upgrade_Owner(&team, &own, &friendly));
	Check("team: not an enemy's", !Library::Delta1::Upgrade_Owner(&team, &own, &enemy));
	Check("all: an enemy's", Library::Delta1::Upgrade_Owner(&all, &own, &enemy));
	Check("0.1's names still", Library::Delta1::Upgrade_Owner(&old, &own, &enemy)
		&& !Library::Delta1::Upgrade_Owner(&old, &own, &friendly));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestEnhancer();
	TestKillSpawns();
	TestGeneral();
	TestUpgradeOwner();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
