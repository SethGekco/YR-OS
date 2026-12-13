// Library Gamma 1 (Ares 0.1): the Type 2 fixes of part (d)'s first half:
// PKT files, the expansions' order, BaseUnit and BuildConst past three,
// the AI's parallel queues, parasites' links and air-to-air.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "parasite/parasiteclass.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "ground/groundtype.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W10a;

namespace {

void TestSwitches()
{
	Library::Clear();
	Check("gamemd: the PKT sections add up", !Library::Gamma1::Fresh_Pkt());
	Check("gamemd: the first three entries", !Library::Gamma1::Whole_Base_Lists());
	Check("nothing opened early", !Library::Gamma1::Opened_Early("EXPANDMD01.MIX"));
	Library::Gamma1::Open_Expansions();
	Check("gamemd: nothing opened early", !Library::Gamma1::Opened_Early("EXPANDMD01.MIX"));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: each PKT on its own", Library::Gamma1::Fresh_Pkt());
	Check("gamma1: every entry", Library::Gamma1::Whole_Base_Lists());
	Check("no name", !Library::Gamma1::Opened_Early(nullptr));
	Library::Clear();
}

void TestParallelQueues()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	BuildingTypeClass & factory = *new BuildingTypeClass; // kept: types outlive the arrays
	factory.Factory = AbstractType::UnitType;
	BuildingTypeClass & yard = *new BuildingTypeClass;
	yard.Factory = AbstractType::UnitType;
	yard.Naval = true;
	FakeBuilding first;
	first.Type = &factory;
	first.Owner = house.get();
	FakeBuilding second;
	second.Type = &factory;
	second.Owner = house.get();
	FakeBuilding naval;
	naval.Type = &yard;
	naval.Owner = house.get();
	house->Buildings.AddItem(&first);
	house->Buildings.AddItem(&second);
	house->Buildings.AddItem(&naval);
	FactoryClass * const busy = reinterpret_cast<FactoryClass *>(&country); // only compared with null

	Library::Clear();
	first.Factory = busy;
	Check("gamemd: every factory produces", !Library::Gamma1::Parallel_Blocked(&second));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: one at a time", Library::Gamma1::Parallel_Blocked(&second));
	Check("gamma1: a naval yard is another kind", !Library::Gamma1::Parallel_Blocked(&naval));
	first.Factory = nullptr;
	Check("gamma1: none busy, it may", !Library::Gamma1::Parallel_Blocked(&second));
	first.Factory = busy;

	CCINIClass * const oldRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	rules.WriteString("GlobalControls", "AllowParallelAIQueues", "yes");
	CCINIClass map;
	map.WriteString("GlobalControls", "AllowParallelAIQueues", "yes");
	CCINIClass::INI_Rules = &rules;
	Library::Gamma1::Read_General(&map);
	Check("gamma1: a map's key is not read", Library::Gamma1::Parallel_Blocked(&second));
	Library::Read_General(&rules);
	Check("gamma1: the rules' AllowParallelAIQueues=yes", !Library::Gamma1::Parallel_Blocked(&second));
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("cleared: the key forgotten", Library::Gamma1::Parallel_Blocked(&second));
	Library::Clear();
	CCINIClass::INI_Rules = oldRules;

	first.Factory = nullptr;
	house->Buildings.Clear();
	Retire(first);
	Retire(second);
	Retire(naval);
}

void TestLinksAndAir()
{
	FakeInfantry squid;
	FakeUnit victim;
	CaptureManagerClass manager(&squid, 1, false);
	ParasiteClass parasite(&squid);
	squid.ParasiteImUsing = &parasite;

	Library::Clear();
	parasite.Victim = &victim;
	Check("gamemd: the links drawn", !Library::Gamma1::Hide_Links(&manager));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: none from inside a victim", Library::Gamma1::Hide_Links(&manager));
	parasite.Victim = nullptr;
	Check("gamma1: outside, drawn", !Library::Gamma1::Hide_Links(&manager));
	squid.ParasiteImUsing = nullptr;
	Library::Clear();

	BulletTypeClass & flak = *new BulletTypeClass;
	flak.AA = true;
	BulletTypeClass & bomb = *new BulletTypeClass;
	WeaponTypeClass & aa = *new WeaponTypeClass;
	aa.Projectile = &flak;
	WeaponTypeClass & ground = *new WeaponTypeClass;
	ground.Projectile = &bomb;
	AircraftTypeClass & type = *new AircraftTypeClass;
	type.Weapon[0].WeaponType = &ground;
	FakeAircraft plane;
	plane.Type = &type;

	Check("gamemd: no air-to-air", !Library::Gamma1::Air_To_Air(&plane));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: no AA weapon, none", !Library::Gamma1::Air_To_Air(&plane));
	type.Weapon[1].WeaponType = &aa;
	Check("gamma1: an AA secondary", Library::Gamma1::Air_To_Air(&plane));
	Library::Clear();
	Check("gamemd again: none", !Library::Gamma1::Air_To_Air(&plane));
}

void TestTemporalChronoGates()
{
	UnitTypeClass & sturdy = *new UnitTypeClass("G1DSTURD");
	sturdy.Warpable = false;
	FakeUnit unit;
	unit.Type = &sturdy;
	Library::Clear();
	Check("gamemd: a temporal hit frees them", !Library::Gamma1::Spares_Unwarpable(&unit));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: Warpable=no keeps them", Library::Gamma1::Spares_Unwarpable(&unit));
	sturdy.Warpable = true;
	Check("gamma1: a warpable one does not", !Library::Gamma1::Spares_Unwarpable(&unit));
	Check("gamma1: no target", !Library::Gamma1::Spares_Unwarpable(nullptr));

	float const oldAmphibious = GroundType::Array[static_cast<int>(LandType::Water)].Cost[6];
	float const oldWheel = GroundType::Array[static_cast<int>(LandType::Water)].Cost[2];
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[6] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[2] = 0.0f;
	sturdy.SpeedType = 6;
	Check("gamma1: an amphibious type swims", Library::Gamma1::Swims(&sturdy));
	sturdy.SpeedType = 2;
	Check("gamma1: a wheeled one sinks", !Library::Gamma1::Swims(&sturdy));
	sturdy.SpeedType = 3;
	Check("gamma1: Hover is gamemd's own", !Library::Gamma1::Swims(&sturdy));
	sturdy.SpeedType = 6;
	Library::Clear();
	Check("gamemd: it sinks", !Library::Gamma1::Swims(&sturdy));
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[6] = oldAmphibious;
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[2] = oldWheel;

	OverlayTypeClass & wall = *new OverlayTypeClass("G1DWALL");
	wall.Wall = true;
	OverlayTypeClass & rocks = *new OverlayTypeClass("G1DROCK");
	BuildingTypeClass & gate = *new BuildingTypeClass("G1DGATE");
	gate.Gate = true;
	BuildingTypeClass & hut = *new BuildingTypeClass("G1DHUT");
	Check("gamemd: no gate on a new wall", !Library::Gamma1::Gate_On_Wall(&gate, wall.ArrayIndex));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: a gate on any wall", Library::Gamma1::Gate_On_Wall(&gate, wall.ArrayIndex));
	Check("gamma1: not on rocks", !Library::Gamma1::Gate_On_Wall(&gate, rocks.ArrayIndex));
	Check("gamma1: not a hut", !Library::Gamma1::Gate_On_Wall(&hut, wall.ArrayIndex));
	Check("gamma1: no overlay", !Library::Gamma1::Gate_On_Wall(&gate, -1));
	Library::Clear();
}

void TestTrainees()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	BuildingTypeClass & hospital = *new BuildingTypeClass("G1DHOSP");
	hospital.Hospital = true;
	BuildingTypeClass & shed = *new BuildingTypeClass("G1DSHED");
	FakeBuilding building;
	building.Type = &shed;
	building.Owner = house.get();
	building.Location = CoordStruct{2 * 256 + 128, 2 * 256 + 128, 0};
	FakeInfantry soldier;
	soldier.Owner = house.get();
	soldier.Type = new InfantryTypeClass("G1DTROOP"); // kept: types outlive the arrays
	FakeLocomotion legs;
	legs.Link_To_Object(&soldier);
	soldier.Locomotor = &legs;
	building.Passengers.AddPassenger(&soldier);

	Library::Clear();
	building.Type = &hospital;
	Library::Gamma1::Eject_Trainees(&building);
	Check("gamemd: the trainee stays inside", building.Passengers.NumPassengers == 1 && soldier.Unlimbos == 0);
	Library::Select(Library::Id::Gamma1);
	building.Type = &shed;
	Library::Gamma1::Eject_Trainees(&building);
	Check("gamma1: another building keeps its passengers", building.Passengers.NumPassengers == 1);
	building.Type = &hospital;
	Library::Gamma1::Eject_Trainees(&building);
	Check("gamma1: the trainee is put down", soldier.Unlimbos == 1 && building.Passengers.NumPassengers == 0);
	Check("gamma1: where the building stands", soldier.LastUnlimboCoords.X == building.Location.X
		&& soldier.LastUnlimboCoords.Y == building.Location.Y);
	Check("gamma1: no UnInit", soldier.UnInits == 0);
	Check("gamma1: setup restored", Unsorted::ScenarioInit == 0);
	Library::Clear();
	soldier.Locomotor = nullptr;
	Retire(building);
}

} // namespace

int main()
{
	static World world;
	TestSwitches();
	TestParallelQueues();
	TestLinksAndAir();
	TestTemporalChronoGates();
	TestTrainees();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
