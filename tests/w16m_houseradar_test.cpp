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
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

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
