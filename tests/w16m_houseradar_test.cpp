// HouseClass's radar and spy satellite checks, the AI's upgrade cell and
// its base node test (wave 16b, middle range).
// Expected values by hand from the disassembly. The radar is kept showing
// mode 3 so that RadarClass::SetAvailable (0x656DF0, verified elsewhere)
// only records the availability and puts mode 1 off (unknown_14B4). The
// spy satellite is tested on a house that is not the player's: the map's
// Reveal and Reshroud (0x577D90, 0x577AB0, verified elsewhere) then only
// set the house's MapIsClear, and no sound is played (only the player's
// house hears one).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "trigger/tactionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

// Check and failures are w10a_world.h's.
World * worldPointer = nullptr;
#define world (*worldPointer)

// Two houses lent to HouseClass's array; the first is the player.
struct Two
{
	Two()
	{
		for (int i = 0; i < 2; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 2;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 3;
	}
	~Two()
	{
		for (HouseClass & house : House) {
			house.Buildings.Clear();
		}
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		SessionClass::Instance.GameMode = 0;
	}
	HouseTypeClass Country[2];
	HouseClass House[2];
	HouseClass * Items[2];
	HouseClass ** SavedItems;
	int SavedCount;
};

// The buildings the tests make are never deleted (their destructors would
// reach far); the object lists are put back.
struct Lists
{
	int Technos = TechnoClass::Array.Count;
	int Foots = FootClass::Array.Count;
	int Logic = LogicClass::Instance.Count;
	~Lists()
	{
		TechnoClass::Array.Count = Technos;
		FootClass::Array.Count = Foots;
		LogicClass::Instance.Count = Logic;
	}
};

// A building that counts: powered, on the map, out of limbo, discovered.
FakeBuilding * Make(BuildingTypeClass * type, HouseClass * owner)
{
	FakeBuilding * const building = new FakeBuilding;
	building->Type = type;
	building->Owner = owner;
	building->InLimbo = false;
	building->IsOnMap = true;
	building->HasPower = true;
	building->DiscoveredByCurrentPlayer = true;
	return building;
}

// The radar showing mode 3: SetAvailable records the answer only.
struct QuietRadar
{
	QuietRadar()
	{
		RadarClass & radar = RadarClass::Instance;
		radar.unknown_14B0 = 3;
		radar.unknown_14AC = 0;
		radar.unknown_14B4 = 0;
		radar.IsAvailableNow = false;
	}
	~QuietRadar()
	{
		RadarClass & radar = RadarClass::Instance;
		radar.unknown_14B0 = 0;
		radar.unknown_14B4 = 0;
		radar.IsAvailableNow = false;
	}
};

// VERIFIES 0x508DF0
void TestUpdateRadar()
{
	world.Reset();
	Two two;
	Lists lists;
	QuietRadar quiet;
	RadarClass & radar = RadarClass::Instance;
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Unsorted::CurrentFrame = 500;
	HouseClass & player = two.House[0];
	HouseClass & other = two.House[1];

	auto Radar = [&](HouseClass & house) {
		house.RecheckRadar = true;
		house.UpdateRadar();
		return radar.IsAvailableNow;
	};

	// Another house: only its flag.
	radar.IsAvailableNow = true;
	Check("radar: another house clears its flag only", Radar(other) && !other.RecheckRadar);
	Check("radar: the player without a radar building", !Radar(player) && !player.RecheckRadar);
	Check("radar: SetAvailable reached (mode 1 put off)", radar.unknown_14B4 == 1);

	scenario.FreeRadar = true;
	Check("radar: the scenario's free radar", Radar(player));
	player.RadarBlackoutTimer.StartTime = 495;
	player.RadarBlackoutTimer.TimeLeft = 10;
	Check("radar: none while blacked out, free or not", !Radar(player));
	player.RadarBlackoutTimer.TimeLeft = 5;
	Check("radar: the blackout over", Radar(player));
	player.RadarBlackoutTimer.StartTime = -1;
	player.RadarBlackoutTimer.TimeLeft = 3;
	Check("radar: a stopped timer with time left blacks out", !Radar(player));
	player.RadarBlackoutTimer.TimeLeft = 0;
	scenario.FreeRadar = false;

	static BuildingTypeClass radarType, plainType;
	radarType.Radar = true;
	FakeBuilding * const dome = Make(&radarType, &player);
	player.Buildings.AddItem(dome);
	player.PowerOutput = 100;
	player.PowerDrain = 50;
	Check("radar: a radar building with power", Radar(player));
	player.PowerDrain = 101;
	Check("radar: low power", !Radar(player));
	player.PowerOutput = 0;
	player.PowerDrain = 0;
	Check("radar: no output, no drain", Radar(player));
	player.PowerDrain = 10;
	Check("radar: no output, some drain", !Radar(player));
	player.PowerOutput = -20;
	player.PowerDrain = 0;
	Check("radar: a negative output and no drain", Radar(player));
	player.PowerOutput = 100;
	player.PowerDrain = 50;

	dome->EMPLockRemaining = 5;
	Check("radar: an EMP lock", !Radar(player));
	dome->EMPLockRemaining = 0;
	dome->BeingWarpedOut = true;
	Check("radar: being warped out", !Radar(player));
	dome->BeingWarpedOut = false;

	// Skipped: unpowered, no radar, in limbo, off the map, being sold.
	dome->HasPower = false;
	Check("radar: unpowered", !Radar(player));
	dome->HasPower = true;
	dome->Type = &plainType;
	Check("radar: not a radar", !Radar(player));
	dome->Type = &radarType;
	dome->InLimbo = true;
	Check("radar: in limbo", !Radar(player));
	dome->InLimbo = false;
	dome->IsOnMap = false;
	Check("radar: off the map", !Radar(player));
	dome->IsOnMap = true;
	dome->CurrentMission = Mission::Selling;
	Check("radar: being sold", !Radar(player));
	dome->CurrentMission = Mission::None;
	dome->QueuedMission = Mission::Selling;
	Check("radar: to be sold", !Radar(player));
	dome->QueuedMission = Mission::None;

	// Only the first that counts decides: one with an EMP lock first.
	FakeBuilding * const second = Make(&radarType, &player);
	player.Buildings.AddItem(second);
	dome->EMPLockRemaining = 9;
	Check("radar: the first decides", !Radar(player));
	dome->EMPLockRemaining = 0;
	dome->HasPower = false;
	Check("radar: a skipped first, the second decides", Radar(player));
	dome->HasPower = true;
	player.Buildings.Clear();
	player.Buildings.AddItem(dome);

	// An undiscovered building: skipped in a campaign by a house a human
	// controls; counted otherwise.
	dome->DiscoveredByCurrentPlayer = false;
	Check("radar: undiscovered counts in a network game", Radar(player));
	SessionClass::Instance.GameMode = 0;
	player.IsHumanPlayer = true;
	Check("radar: undiscovered skipped by a human's campaign house", !Radar(player));
	player.IsHumanPlayer = false;
	player.IsInPlayerControl = true;
	Check("radar: also under player control", !Radar(player));
	player.IsInPlayerControl = false;
	Check("radar: counted for a computer's campaign house", Radar(player));
	dome->DiscoveredByCurrentPlayer = true;
	SessionClass::Instance.GameMode = 3;

	// LIBRARY Delta6 trigger action 609 Set Radar Mode (Phobos 0.5): the
	// trigger's house: 3 off, 2 on (no radar building, a blackout), 1 free
	// (as FreeRadar=: not in a blackout), 0 gamemd's; Delta 5 none.
	{
		TActionClass action;
		action.ActionKind = 609;
		auto mode = [&](Library::Id id, int value) {
			Library::Clear();
			Library::Select(id);
			action.Param3 = value;
			player.RecheckRadar = false;
			int const answer = Library::Delta6::Trigger_Action(&action, &player);
			player.UpdateRadar(); // as UpdatePower would, once RecheckRadar is set
			return answer;
		};
		CheckIs("delta5: action 609 not ours", mode(Library::Id::Delta5, 3), -1);
		Check("delta5: the radar as before", Radar(player));
		CheckIs("delta6: action 609 is ours", mode(Library::Id::Delta6, 3), 1);
		Check("delta6 609 mode 3: the radar off", !Radar(player));
		mode(Library::Id::Delta6, 2);
		player.Buildings.Clear();
		player.RadarBlackoutTimer.StartTime = 495;
		player.RadarBlackoutTimer.TimeLeft = 10;
		Check("delta6 609 mode 2: on without a radar, in a blackout", Radar(player));
		mode(Library::Id::Delta6, 1);
		Check("delta6 609 mode 1: free, not in a blackout", !Radar(player));
		player.RadarBlackoutTimer.TimeLeft = 0;
		Check("delta6 609 mode 1: free without a radar", Radar(player));
		mode(Library::Id::Delta6, 0);
		Check("delta6 609 mode 0: gamemd's (no radar building)", !Radar(player));
		player.Buildings.AddItem(dome);
		Check("delta6 609 mode 0: gamemd's (a radar building)", Radar(player));
		// 610: the house's TeamDelays.
		action.ActionKind = 610;
		action.Param3 = 77;
		CheckIs("delta6: action 610 is ours", Library::Delta6::Trigger_Action(&action, &other), 1);
		CheckIs("delta6 610: the house's delay", Library::Delta6::Team_Delay(&other, 900), 77);
		CheckIs("delta6 610: another house's: the rules'", Library::Delta6::Team_Delay(&player, 900), 900);
		action.Param3 = -1;
		Library::Delta6::Trigger_Action(&action, &other);
		CheckIs("delta6 610 below 0: the rules' again", Library::Delta6::Team_Delay(&other, 900), 900);
		Library::Clear();
	}

	ScenarioClass::Instance = nullptr;
}

// LIBRARY Delta6 trigger action 511 Undeploy Building to Waypoint (Phobos
// 0.5): the type's name kept from the map line, the house's buildings of
// that type (or <All>) that undeploy pack up for the waypoint.
void TestUndeployAction()
{
	world.Reset();
	Two two;
	Lists lists;
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Waypoints[0] = CellStruct{5, 5};
	scenario.Waypoints[1] = CellStruct{0, 0};
	HouseClass & player = two.House[0];
	HouseClass & other = two.House[1];
	two.Country[0].ArrayIndex = 0;
	two.Country[1].ArrayIndex = 1;
	static UnitTypeClass mcv("D6UMCV");
	static BuildingTypeClass yard("D6UYARD"), camp("D6UCAMP"), wall("D6UWALL");
	yard.UndeploysInto = &mcv;
	camp.UndeploysInto = &mcv;
	FakeBuilding * const yardOne = Make(&yard, &player);
	FakeBuilding * const campOne = Make(&camp, &player);
	FakeBuilding * const wallOne = Make(&wall, &player);
	FakeBuilding * const yardTwo = Make(&yard, &other);
	for (FakeBuilding * building : {yardOne, campOne, wallOne, yardTwo}) {
		building->IsAlive = true;
		building->HasBuildUp = true;
		building->Owner->Buildings.AddItem(building);
	}
	CellClass * const target = MapClass::Instance.GetCellAt(CellStruct{5, 5});

	// The map line's argument: kept in Text for 511 in Delta 6 only.
	auto Read = [](Library::Id id, int kind, char const * argument) {
		Library::Clear();
		Library::Select(id);
		TActionClass action;
		action.ActionKind = kind;
		Library::Delta6::Read_Action_Argument(&action, argument);
		return std::string(action.Text);
	};
	Check("delta5: 511's argument not kept", Read(Library::Id::Delta5, 511, "D6UYARD").empty());
	Check("delta6: another kind's argument not kept", Read(Library::Id::Delta6, 510, "D6UYARD").empty());
	Check("delta6: 511's argument kept, blanks dropped", Read(Library::Id::Delta6, 511, " D6UYARD ") == "D6UYARD");

	TActionClass action;
	action.ActionKind = 511;
	action.Param3 = -1; // the trigger's house
	action.Waypoint = 1; // not defined
	std::strcpy(action.Text, "d6uyard");
	CheckIs("delta6 511: no such waypoint: not carried out", Library::Delta6::Trigger_Action(&action, &player), 0);
	Check("delta6 511: nothing packs up", yardOne->GetCurrentMission() != Mission::Selling);
	action.Waypoint = 0;
	CheckIs("delta6 511: carried out", Library::Delta6::Trigger_Action(&action, &player), 1);
	Check("delta6 511: the type's building packs up (case aside)", yardOne->GetCurrentMission() == Mission::Selling);
	Check("delta6 511: told where to go", yardOne->ArchiveTarget == target);
	Check("delta6 511: another type stays", campOne->GetCurrentMission() != Mission::Selling && campOne->ArchiveTarget == nullptr);
	Check("delta6 511: another house's stays", yardTwo->GetCurrentMission() != Mission::Selling);

	// <All>: every type that undeploys, of the house given by index.
	std::strcpy(action.Text, "<All>");
	action.Param3 = 1; // the second country
	Library::Delta6::Trigger_Action(&action, &player);
	Check("delta6 511 <All>: the house by index", yardTwo->GetCurrentMission() == Mission::Selling);
	Check("delta6 511 <All>: the index's house only", campOne->GetCurrentMission() != Mission::Selling);
	action.Param3 = -1;
	campOne->InLimbo = true;
	Library::Delta6::Trigger_Action(&action, &player);
	Check("delta6 511: in limbo: left", campOne->GetCurrentMission() != Mission::Selling);
	campOne->InLimbo = false;
	Library::Delta6::Trigger_Action(&action, &player);
	Check("delta6 511 <All>: every type that undeploys", campOne->GetCurrentMission() == Mission::Selling);
	Check("delta6 511 <All>: not one that does not", wallOne->GetCurrentMission() != Mission::Selling && wallOne->ArchiveTarget == nullptr);

	Library::Clear();
	CheckIs("delta5: 511 not ours", Library::Delta6::Trigger_Action(&action, &player), -1);
	for (FakeBuilding * building : {yardOne, campOne, wallOne, yardTwo}) {
		building->ArchiveTarget = nullptr;
	}
	ScenarioClass::Instance = nullptr;
}

// VERIFIES 0x508F60
void TestUpdateSpySat()
{
	world.Reset();
	Two two;
	Lists lists;
	HouseClass & house = two.House[1]; // not the player's: no sounds
	auto SpySat = [&]() {
		house.RecheckRadar = true;
		house.UpdateSpySat();
		return house.SpySatActive;
	};
	Check("spy sat: none", !SpySat() && !house.RecheckRadar && !house.MapIsClear);

	static BuildingTypeClass satType, plainType;
	satType.SpySat = true;
	FakeBuilding * const sat = Make(&satType, &house);
	sat->HasPower = false; // power is not asked
	house.Buildings.AddItem(sat);
	Check("spy sat: on, the map revealed to the house", SpySat() && house.MapIsClear);
	house.MapIsClear = false;
	Check("spy sat: already on, nothing revealed again", SpySat() && !house.MapIsClear);
	house.MapIsClear = true;
	sat->BeingWarpedOut = true;
	Check("spy sat: warped out, off, the map reshrouded", !SpySat() && !house.MapIsClear);
	house.MapIsClear = true;
	Check("spy sat: already off, nothing reshrouded", !SpySat() && house.MapIsClear);
	sat->BeingWarpedOut = false;
	Check("spy sat: back on", SpySat());

	sat->QueuedMission = Mission::Selling;
	Check("spy sat: to be sold", !SpySat());
	sat->QueuedMission = Mission::None;
	sat->Type = &plainType;
	Check("spy sat: not a satellite", !SpySat());
	sat->Type = &satType;
	sat->InLimbo = true;
	Check("spy sat: in limbo", !SpySat());
	sat->InLimbo = false;
	sat->IsOnMap = false;
	Check("spy sat: off the map", !SpySat());
	sat->IsOnMap = true;

	// The first that counts decides: a warped-out first turns it off even
	// with a good second.
	FakeBuilding * const second = Make(&satType, &house);
	house.Buildings.AddItem(second);
	sat->BeingWarpedOut = true;
	Check("spy sat: the first decides", !SpySat());
	sat->BeingWarpedOut = false;

	// Undiscovered: counted by a house that is not the player's in a
	// network game; skipped in a campaign by a house a human controls.
	sat->DiscoveredByCurrentPlayer = false;
	second->DiscoveredByCurrentPlayer = false;
	Check("spy sat: undiscovered, another network house", SpySat());
	SessionClass::Instance.GameMode = 0;
	house.IsInPlayerControl = true;
	Check("spy sat: undiscovered, a human's campaign house", !SpySat());
	house.IsInPlayerControl = false;
	Check("spy sat: undiscovered, a computer's campaign house", SpySat());
}

// VERIFIES 0x506B90
void TestFindUpgradeCell()
{
	world.Reset();
	Two two;
	Lists lists;
	HouseClass & house = two.House[1];
	HouseClass & other = two.House[0];
	static BuildingTypeClass power, barracks, upgrade;
	std::strcpy(power.ID, "GAPOWR");
	std::strcpy(barracks.ID, "GAPILE");
	power.Upgrades = 3;
	std::strcpy(upgrade.ID, "GAPOWRUP");
	std::strcpy(upgrade.PowersUpBuilding, "gapowr"); // FindIndex ignores case
	upgrade.PowersUpToLevel = -1;
	BuildingTypeClass * typeItems[2] = {&barracks, &power};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, typeItems, 2);

	auto At = [](FakeBuilding * building, int x, int y) {
		building->Location = CoordStruct{x, y, 0};
		return building;
	};
	FakeBuilding * const a = At(Make(&power, &house), 5 * 256 + 128, 6 * 256 + 128);
	FakeBuilding * const b = At(Make(&power, &house), 7 * 256 + 10, 8 * 256 + 255);
	FakeBuilding * const theirs = At(Make(&power, &other), 1 * 256, 1 * 256);
	FakeBuilding * const pile = At(Make(&barracks, &house), 2 * 256, 2 * 256);
	BuildingClass * buildingItems[4] = {theirs, pile, a, b};
	LentArray<BuildingClass *> lentBuildings(BuildingClass::Array, buildingItems, 4);

	auto Find = [&]() {
		CellStruct cell{9, 9};
		CellStruct * const answer = house.FindUpgradeCell(&cell, &upgrade);
		return answer == &cell ? cell : CellStruct{-99, -99};
	};
	auto Is = [](CellStruct const & cell, int x, int y) { return cell.X == x && cell.Y == y; };

	// To the next level: the fewest upgrades, the first of equals.
	Check("upgrade: the first of two bare plants", Is(Find(), 5, 6));
	a->UpgradeLevel = 2;
	b->UpgradeLevel = 1;
	Check("upgrade: the one with fewer upgrades", Is(Find(), 7, 8));
	a->UpgradeLevel = 3;
	b->UpgradeLevel = 3;
	Check("upgrade: none can take more", Is(Find(), 0, 0));

	// To a set level: the last one without upgrades.
	upgrade.PowersUpToLevel = 2;
	a->UpgradeLevel = 0;
	b->UpgradeLevel = 0;
	Check("upgrade, set level: the last bare one", Is(Find(), 7, 8));
	b->UpgradeLevel = 1;
	Check("upgrade, set level: an upgraded one passed over", Is(Find(), 5, 6));
	upgrade.PowersUpToLevel = -1;

	// The cell is the location over 256, toward zero.
	b->UpgradeLevel = 3;
	a->Location = CoordStruct{-300, 700, 0};
	Check("upgrade: a negative coordinate rounds toward zero", Is(Find(), -1, 2));

	// No building type of that name.
	std::strcpy(upgrade.PowersUpBuilding, "NAPOWR");
	Check("upgrade: no such type", Is(Find(), 0, 0));
}

// VERIFIES 0x50CAD0
void TestIsBaseNodeReady()
{
	world.Reset();
	Two two;
	Lists lists;
	HouseClass & house = two.House[1];
	HouseClass & other = two.House[0];
	RulesClass & rules = *RulesClass::Instance;
	rules.AISlaveMinerNumber.Clear();
	rules.AISlaveMinerNumber.AddItem(4);
	rules.AISlaveMinerNumber.AddItem(3);
	rules.AISlaveMinerNumber.AddItem(2);
	rules.AIRestrictReplaceTime = 500;
	static BuildingTypeClass refinery, gun, plant, plain, wall;
	refinery.ResourceGatherer = true;
	refinery.ResourceDestination = true;
	gun.Weapon[0].WeaponType = reinterpret_cast<WeaponTypeClass *>(&gun); // never read
	plant.Power = 100;
	wall.Wall = true;
	BuildingTypeClass * typeItems[5] = {&refinery, &gun, &plant, &plain, &wall};
	LentArray<BuildingTypeClass *> lentTypes(BuildingTypeClass::Array, typeItems, 5);
	auto Ready = [&](int index) {
		BaseNodeClass node;
		node.BuildingTypeIndex = index;
		node.MapCoords = CellStruct{5, 5};
		return house.IsBaseNodeReady(node);
	};

	Check("node: no type", Ready(-1));
	Check("node: a type index past the array", !Ready(5));
	// Refineries: fewer harvesters than the difficulty's number.
	house.AIDifficulty = 1;
	house.CountResourceGatherers = 2;
	Check("node: a refinery, fewer harvesters than 3", Ready(0));
	house.CountResourceGatherers = 3;
	Check("node: a refinery, 3 harvesters", !Ready(0));
	house.AIDifficulty = 0;
	Check("node: a refinery, 3 of 4 on hard", Ready(0));
	refinery.ResourceDestination = false;
	SessionClass::Instance.GameMode = 0;
	Check("node: a harvester-only type in the campaign", Ready(0));
	SessionClass::Instance.GameMode = 3;
	refinery.ResourceDestination = true;

	Check("node: a gun", Ready(1));
	Check("node: a power plant", Ready(2));
	Unsorted::CurrentFrame = 1000;
	house.LATime = 500;
	Check("node: a plain building after the wait", Ready(3));
	house.LATime = 501;
	Check("node: a plain building before it", !Ready(3));
	SessionClass::Instance.GameMode = 0;
	Check("node: anything in the campaign", Ready(3) && Ready(4));
	SessionClass::Instance.GameMode = 3;

	// A wall: next to one of the house's buildings.
	bool const wasActive = Game::IsActive;
	Game::IsActive = true;
	Check("node: a wall alone", !Ready(4));
	FakeBuilding * const mine = Make(&plain, &house);
	FakeBuilding * const theirs = Make(&plain, &other);
	CellClass & southWest = world.At(5 + Unsorted::AdjacentCell[5].X, 5 + Unsorted::AdjacentCell[5].Y);
	CellClass & north = world.At(5 + Unsorted::AdjacentCell[0].X, 5 + Unsorted::AdjacentCell[0].Y);
	CellClass & here = world.At(5, 5);
	southWest.FirstObject = theirs;
	Check("node: a wall next to another house's building", !Ready(4));
	north.FirstObject = mine;
	Check("node: a wall next to the house's building", Ready(4));
	north.FirstObject = nullptr;
	here.FirstObject = mine;
	Check("node: the building on the node's own cell does not count", !Ready(4));
	here.FirstObject = nullptr;
	southWest.FirstObject = mine;
	Check("node: the last neighbour looked at", Ready(4));
	southWest.FirstObject = nullptr;
	Game::IsActive = wasActive;
	rules.AISlaveMinerNumber.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	TestUpdateRadar();
	TestUndeployAction();
	TestUpdateSpySat();
	TestFindUpgradeCell();
	TestIsBaseNodeReady();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
