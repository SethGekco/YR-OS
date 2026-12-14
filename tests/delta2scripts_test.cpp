// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch i: waypoints past 701
// (ScenarioClass's waypoint functions, their letters), team script
// actions 71 to 73, stationary vehicles and Ares' GenericWarhead super
// weapon setting off Delta 2's warhead keys (src/library/delta2scripts.cpp,
// delta2waypoints.cpp), on the wave 10a world. The hooks in
// UnitClass::SetDestination, its mouse actions and Update, TeamClass's
// script step and Gamma 1's GenericWarhead are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "scenario/scenarioclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/waypointname.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

bool Named(int index, char const * name)
{
	return std::strcmp(Waypoint::Name(index), name) == 0;
}

void TestWaypoints(World & world)
{
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	Library::Clear();
	CellStruct none{};
	Check("not chosen: 702 not ours", !Library::Delta2::Far_Waypoint(702, &none));
	Check("not chosen: not defined (gamemd)", !scenario.IsDefinedWaypoint(702));
	Check("not chosen: ZZ is 701", Waypoint::Index("ZZ") == 701 && Named(701, "ZZ"));
	CheckIs("not chosen: AAA read as AA", Waypoint::Index("AAA"), 26);

	Library::Select(Library::Id::Delta2);
	Check("ZZ still 701", Waypoint::Index("zz") == 701 && Named(701, "ZZ"));
	Check("702 is AAA", Named(702, "AAA") && Waypoint::Index("AAA") == 702);
	Check("ZZZ and AAAA", Named(18277, "ZZZ") && Waypoint::Index("aaaa") == 18278);
	Check("the last: FXSHRXX", Named(2147483647, "FXSHRXX") && Waypoint::Index("FXSHRXX") == 2147483647);
	Check("A and B as gamemd's", Waypoint::Index("A") == 0 && Named(1, "B") && Named(-1, ""));

	CellStruct const cell{5, 6};
	Check("undefined", !scenario.IsDefinedWaypoint(800));
	scenario.SetWaypoint(800, cell);
	Check("800 defined", scenario.IsDefinedWaypoint(800));
	CellStruct got{};
	scenario.GetWaypointCoords(&got, 800);
	Check("800's cell", got.X == 5 && got.Y == 6);
	Check("800's cell object", scenario.GetWaypointCell(800) == &world.At(5, 6));
	scenario.ClearWaypoint(800);
	Check("800 cleared", !scenario.IsDefinedWaypoint(800));
	scenario.GetWaypointCoords(&got, 800);
	Check("cleared: the undefined cell", got.X == 0 && got.Y == 0);

	CCINIClass ini;
	ini.WriteString("Waypoints", "0", "5005");
	ini.WriteString("Waypoints", "702", "6006");
	ini.WriteString("Waypoints", "2147483647", "7005");
	ini.WriteString("Waypoints", "2147483648", "5006");
	ini.WriteString("Waypoints", "X1", "5007");
	world.At(6, 6).Flags = 0;
	scenario.ReadWaypoints(ini);
	Check("0: gamemd's", scenario.IsDefinedWaypoint(0));
	CheckIs("two past 701 (not past 2147483647, not X1)", Library::Delta2::Far_Waypoint_Count(), 2);
	scenario.GetWaypointCoords(&got, 2147483647);
	Check("2147483647's cell", got.X == 5 && got.Y == 7);
	Check("its cell marked", (world.At(6, 6).Flags & 4) != 0);
	CCINIClass out;
	scenario.WriteWaypoints(out);
	CheckIs("702 written", out.ReadInteger("Waypoints", "702", 0), 6006);
	CheckIs("2147483647 written", out.ReadInteger("Waypoints", "2147483647", 0), 7005);
	scenario.ClearWaypoints();
	CheckIs("cleared all", Library::Delta2::Far_Waypoint_Count(), 0);
	Library::Clear();
}

void Member(FakeUnit & unit, UnitTypeClass & type, HouseClass * owner, FootClass * next)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.NextTeamMember = next;
}

void TestScripts(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & apc = *new UnitTypeClass("D2IAPC");     // kept
	apc.Passengers = 3;
	apc.SizeLimit = 2.0;
	UnitTypeClass & bike = *new UnitTypeClass("D2IBIKE");   // kept
	static_cast<TechnoTypeClass &>(bike).Size = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("D2ITANK");   // kept
	static_cast<TechnoTypeClass &>(tank).Size = 3.0;
	tank.Ammo = 5;

	FakeUnit transport;
	FakeUnit first;
	FakeUnit second;
	FakeUnit big;
	Member(big, tank, house.get(), nullptr);
	Member(second, bike, house.get(), &big);
	Member(first, bike, house.get(), &second);
	Member(transport, apc, house.get(), &first);
	TeamClass team;
	team.Owner = house.get();
	team.FirstUnit = &transport;
	ScriptActionNode node{};
	node.Action = 72;

	Library::Clear();
	Check("not chosen: 72 not ours", !Library::Delta2::Script_Step(&team, node, true));
	Library::Select(Library::Id::Delta2);
	team.StepCompleted = false;
	Check("72 taken", Library::Delta2::Script_Step(&team, node, true) && team.StepCompleted);
	Check("the first bike sent in", first.LastDestinationSet == &transport && first.QueuedMission == Mission::Enter);
	Check("no room for the second (2 + 2 > 3)", second.LastDestinationSet == nullptr);
	Check("the tank too big (Size 3 > SizeLimit 2)", big.LastDestinationSet == nullptr);
	Check("the transport stays", transport.LastDestinationSet == nullptr);

	node.Action = 73;
	team.StepCompleted = false;
	big.Ammo = 2;
	Library::Delta2::Script_Step(&team, node, true);
	Check("73: the tank not full: waits", !team.StepCompleted);
	big.Ammo = 5;
	Library::Delta2::Script_Step(&team, node, false);
	Check("73: full: on", team.StepCompleted);

	node.Action = 71;
	node.Argument = 4;
	team.StepCompleted = false;
	Library::Delta2::Script_Step(&team, node, true);
	Check("71: area guard", first.QueuedMission == Mission::Area_Guard && big.QueuedMission == Mission::Area_Guard);
	Check("71: guarding", !team.StepCompleted);
	Unsorted::CurrentFrame += 59;
	Library::Delta2::Script_Step(&team, node, false);
	Check("71: 59 frames of 60: guarding", !team.StepCompleted);
	Unsorted::CurrentFrame += 1;
	Library::Delta2::Script_Step(&team, node, false);
	Check("71: 4 seconds: on", team.StepCompleted);

	node.Action = 74;
	Check("74 not ours", !Library::Delta2::Script_Step(&team, node, true));
	team.FirstUnit = nullptr;
	team.Owner = nullptr;
	Library::Clear();
}

void TestStationary(World & world)
{
	world.Reset();
	UnitTypeClass & turret = *new UnitTypeClass("D2ITURRET"); // kept
	UnitTypeClass & mover = *new UnitTypeClass("D2IMOVER");   // kept
	UnitTypeClass & unset = *new UnitTypeClass("D2IUNSET");   // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D2IMAN"); // kept
	CCINIClass ini;
	ini.WriteString("D2ITURRET", "Speed", "0");
	ini.WriteString("D2IMOVER", "Speed", "6");
	ini.WriteString("D2IMAN", "Speed", "0");
	FakeUnit still;
	still.Type = &turret;
	FakeUnit moving;
	moving.Type = &mover;
	FakeUnit plain;
	plain.Type = &unset;
	FakeInfantry walker;
	walker.Type = &man;

	Library::Clear();
	Library::Read_Techno_Type(&turret, &ini);
	Check("not chosen: moves", !Library::Delta2::Stationary(&still));
	Library::Select(Library::Id::Delta2);
	Library::Read_Techno_Type(&turret, &ini);
	Library::Read_Techno_Type(&mover, &ini);
	Library::Read_Techno_Type(&unset, &ini);
	Library::Read_Techno_Type(&man, &ini);
	Check("Speed=0: stationary", Library::Delta2::Stationary(&still));
	Check("Speed=6: moves", !Library::Delta2::Stationary(&moving));
	Check("no Speed=: moves", !Library::Delta2::Stationary(&plain));
	Check("infantry: not a vehicle", !Library::Delta2::Stationary(&walker));
	CCINIClass map;
	map.WriteString("D2ITURRET", "Speed", "4");
	Library::Read_Techno_Type(&turret, &map);
	Check("a map's Speed=4: moves", !Library::Delta2::Stationary(&still));
	Library::Clear();
}

void TestGenericWarhead(World & world)
{
	world.Reset();
	WarheadTypeClass & warhead = *new WarheadTypeClass("D2IGENERIC"); // kept
	CCINIClass ini;
	ini.WriteString("D2IGENERIC", "RemoveDisguise", "yes");
	UnitTypeClass & van = *new UnitTypeClass("D2ISPYVAN"); // kept
	FakeUnit spy;
	spy.Type = &van;
	spy.IsAlive = true;
	spy.IsOnMap = true;
	spy.InLimbo = false;
	spy.Health = 100;
	spy.Disguised = true;
	spy.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	world.At(5, 5).FirstObject = &spy;
	CoordStruct const where{5 * 256 + 128, 5 * 256 + 128, 0};

	Library::Clear();
	Library::Read_Warhead_Type(&warhead, &ini);
	Library::Delta2::Generic_Warhead_Detonated(&warhead, where, nullptr, CellStruct{5, 5});
	Check("not chosen: disguised", spy.Disguised);
	Library::Select(Library::Id::Delta2);
	Library::Read_Warhead_Type(&warhead, &ini);
	Library::Delta2::Generic_Warhead_Detonated(&warhead, where, nullptr, CellStruct{4, 4});
	Check("another cell: disguised", spy.Disguised);
	Library::Delta2::Generic_Warhead_Detonated(&warhead, where, nullptr, CellStruct{5, 5});
	Check("the target cell's techno: undisguised", !spy.Disguised);
	world.At(5, 5).FirstObject = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestWaypoints(world);
	TestScripts(world);
	TestStationary(world);
	TestGenericWarhead(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
