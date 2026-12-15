// VERIFIES 0x4FEA60
// VERIFIES 0x65EAB0
//
// HouseClass: the vehicle a computer house builds next, and the spy planes
// it sends (wave 14b, middle range). Expected values by hand from the
// disassembly; random picks are replayed on a copy of Scenario's
// Randomizer, and the spy planes' edge cell is MapClass::PickCellOnEdge's
// own answer (converted and tested elsewhere), replayed the same way after
// the draw each plane's TechnoClass constructor makes.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Two countries lent to HouseTypeClass's array ("Alpha" index 0, "Beta"
// index 1) and a computer house of the first.
struct Countries
{
	Countries()
	{
		std::strcpy(Country[0].ID, "Alpha");
		std::strcpy(Country[0].Name, "Alpha");
		std::strcpy(Country[1].ID, "Beta");
		std::strcpy(Country[1].Name, "Beta");
		for (int i = 0; i < 2; ++i) {
			Country[i].ArrayIndex = i;
			Items[i] = &Country[i];
		}
		std::strcpy(Country[0].ParentCountry, "Alpha");
		SavedItems = HouseTypeClass::ArrayItems;
		SavedCount = HouseTypeClass::ArrayCount;
		HouseTypeClass::ArrayItems = Items;
		HouseTypeClass::ArrayCount = 2;
		House.Type = &Country[0];
		House.ArrayIndex = 0;
		House.AIDifficulty = 1;
		House.Balance = 1000;
		House.TechLevel = 1;
	}
	~Countries()
	{
		HouseTypeClass::ArrayItems = SavedItems;
		HouseTypeClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[2];
	HouseTypeClass * Items[2];
	HouseTypeClass ** SavedItems;
	int SavedCount;
	HouseClass House;
};

void Buildable(TechnoTypeClass & type, unsigned owners)
{
	type.OwnerFlags = owners;
	type.RequiredHouses = 0xFFFFFFFFu;
	type.ForbiddenHouses = 0xFFFFFFFFu;
	type.AIBasePlanningSide = -1;
	type.TechLevel = 0;
}

void Fill(DynamicVectorClass<int> & vector, int value)
{
	vector.Clear();
	for (int difficulty = 0; difficulty < 3; ++difficulty) {
		vector.AddItem(value);
	}
}

// --- 0x4FEA60: the harvester --------------------------------------------------

void TestHarvester()
{
	world.Reset();
	Countries countries;
	HouseClass & house = countries.House;
	RulesClass & rules = world.Rules;
	static UnitTypeClass foreign; // not Alpha's
	static UnitTypeClass harvester;
	static BuildingTypeClass refinery;
	Buildable(foreign, 2u);
	foreign.ArrayIndex = 6;
	Buildable(harvester, 1u);
	harvester.ArrayIndex = 7;
	harvester.TechLevel = 1;
	Buildable(refinery, 1u);
	rules.HarvesterUnit.Clear();
	rules.HarvesterUnit.AddItem(&foreign);
	rules.HarvesterUnit.AddItem(&harvester);
	rules.BuildRefinery.Clear();
	rules.BuildRefinery.AddItem(&refinery);
	Fill(rules.HarvestersPerRefinery, 2);
	Fill(rules.AISlaveMinerNumber, 1);
	Fill(rules.FillEarliestTeamProbability, 0);
	rules.IQHarvester = 3;
	house.IQLevel2 = 3;
	house.CountResourceDestinations = 2; // two refineries: four harvesters wanted
	house.CountResourceGatherers = 3;

	// Already chosen: nothing changes, nothing drawn.
	house.ProducingUnitTypeIndex = 4;
	Randomizer before = world.Scenario.Random;
	Check("vehicle: 15 frames", house.AI_VehicleConstructionUpdate() == 15);
	Check("vehicle: a choice made stays", house.ProducingUnitTypeIndex == 4
		&& before.Random() == world.Scenario.Random.Random());

	auto pick = [&] {
		house.ProducingUnitTypeIndex = -1;
		house.AI_VehicleConstructionUpdate();
		return house.ProducingUnitTypeIndex;
	};
	Check("vehicle: three of four harvesters, Alpha's harvester", pick() == 7);
	house.CountResourceGatherers = 4;
	Check("vehicle: four of four, none (no team wants anything)", pick() == -1);
	// No refinery Alpha may build: AISlaveMinerNumber (1) is the number.
	refinery.OwnerFlags = 2u;
	house.CountResourceGatherers = 1;
	Check("vehicle: no refinery, one of one", pick() == -1);
	house.CountResourceGatherers = 0;
	Check("vehicle: no refinery, none of one", pick() == 7);
	refinery.OwnerFlags = 1u;
	house.CountResourceGatherers = 3;
	house.IQLevel2 = 2;
	Check("vehicle: not clever enough", pick() == -1);
	house.IQLevel2 = 3;
	house.IsTiberiumShort = true;
	Check("vehicle: short of ore", pick() == -1);
	house.IsTiberiumShort = false;
	house.IsHumanPlayer = true;
	Check("vehicle: a human's house", pick() == -1);
	house.IsHumanPlayer = false;
	harvester.TechLevel = 2;
	Check("vehicle: above the house's tech level", pick() == -1);
	harvester.TechLevel = -1; // 0xFFFFFFFF unsigned
	Check("vehicle: tech level -1 (unsigned)", pick() == -1);
	harvester.TechLevel = 1;
	Check("vehicle: the harvester again", pick() == 7);

	// No harvester type for Alpha: fewer gatherers than AISlaveMinerNumber
	// build what the first buildable refinery undeploys into.
	rules.HarvesterUnit.Clear();
	rules.HarvesterUnit.AddItem(&foreign);
	static UnitTypeClass miner;
	miner.ArrayIndex = 9;
	refinery.UndeploysInto = &miner;
	house.CountResourceGatherers = 0;
	Check("vehicle: the slave miner", pick() == 9);
	house.CountResourceGatherers = 1;
	Check("vehicle: enough slave miners", pick() == -1);
	house.CountResourceGatherers = 0;
	refinery.UndeploysInto = nullptr;
	Check("vehicle: a refinery that undeploys into nothing", pick() == -1);

	rules.HarvesterUnit.Clear();
	rules.BuildRefinery.Clear();
}

// --- 0x4FEA60: the teams' vehicles --------------------------------------------

void TestTeams()
{
	world.Reset();
	Countries countries;
	HouseClass & house = countries.House;
	HouseClass other;
	RulesClass & rules = world.Rules;
	rules.HarvesterUnit.Clear();
	rules.BuildRefinery.Clear();
	Fill(rules.AISlaveMinerNumber, 0);

	// Six vehicle types: t4 costs more than the house has, t5 may not be
	// built.
	static UnitTypeClass types[6];
	UnitTypeClass * items[6];
	for (int i = 0; i < 6; ++i) {
		Buildable(types[i], 1u);
		types[i].ArrayIndex = i;
		types[i].Cost = 100;
		items[i] = &types[i];
	}
	types[4].Cost = 5000;
	types[5].Unbuildable = true;
	LentArray<UnitTypeClass *> lentTypes(UnitTypeClass::Array, items, 6);
	static InfantryTypeClass rifle;

	TaskForceClass big;
	big.CountEntries = 6;
	big.Entries[0] = TaskForceEntryStruct{2, &types[1]};
	big.Entries[1] = TaskForceEntryStruct{2, &types[2]};
	big.Entries[2] = TaskForceEntryStruct{1, &types[3]};
	big.Entries[3] = TaskForceEntryStruct{1, &types[4]};
	big.Entries[4] = TaskForceEntryStruct{1, &types[5]};
	big.Entries[5] = TaskForceEntryStruct{1, &rifle};
	TaskForceClass small;
	small.CountEntries = 1;
	small.Entries[0] = TaskForceEntryStruct{1, &types[0]};
	TaskForceClass many;
	many.CountEntries = 1;
	many.Entries[0] = TaskForceEntryStruct{3, &types[0]};
	TaskForceClass extra;
	extra.CountEntries = 1;
	extra.Entries[0] = TaskForceEntryStruct{1, &types[1]};

	TeamTypeClass bigType, smallType, manyType, extraType;
	bigType.TaskForce = &big;
	smallType.TaskForce = &small;
	manyType.TaskForce = &many;
	extraType.TaskForce = &extra;
	extraType.Reinforce = true;

	TeamClass first;       // frame 50: t1 x2, t2 x2, t3, t4, t5 and an infantry type
	first.Type = &bigType;
	first.Owner = &house;
	first.CreationFrame = 50;
	TeamClass earliest;    // frame 20: t0
	earliest.Type = &smallType;
	earliest.Owner = &house;
	earliest.CreationFrame = 20;
	TeamClass foreign;     // another house's: not counted
	foreign.Type = &manyType;
	foreign.Owner = &other;
	foreign.CreationFrame = 5;
	TeamClass forced;      // forced active, not reinforcing: not counted
	forced.Type = &manyType;
	forced.Owner = &house;
	forced.CreationFrame = 1;
	forced.IsForcedActive = true;
	TeamClass reinforcing; // formed but reinforcing, not at full strength: t1
	reinforcing.Type = &extraType;
	reinforcing.Owner = &house;
	reinforcing.CreationFrame = 60;
	reinforcing.IsForcedActive = true;
	reinforcing.IsHasBeen = true;
	int const before = TeamClass::Array.Count;
	for (TeamClass * team : {&first, &earliest, &foreign, &forced, &reinforcing}) {
		TeamClass::Array.AddItem(team);
	}
	TeamClass::Array.AddItem(nullptr);

	// A unit of t1 the house could recruit takes one off; one in limbo and
	// another house's do not.
	FakeUnit spare, limbo, theirs;
	spare.Type = &types[1];
	spare.Owner = &house;
	spare.RecruitableA = true;
	limbo.Type = &types[1];
	limbo.Owner = &house;
	limbo.RecruitableA = true;
	limbo.InLimbo = true;
	theirs.Type = &types[2];
	theirs.Owner = &other;
	theirs.RecruitableA = true;
	UnitClass * units[] = {&spare, nullptr, &limbo, &theirs};
	LentArray<UnitClass *> lentUnits(UnitClass::Array, units, 4);

	// Wanted: t0 1 (frame 20), t1 2 + 1 - 1 = 2 (frame 50), t2 2, t3 1,
	// t4 1 (too dear), t5 1 (unbuildable). The list: t0, then t1 starts it
	// again (2 > 1), t2 joins (2), t3 joins though wanted less (quirk):
	// t1, t2, t3. The earliest team's: t0.
	auto pick = [&] {
		house.ProducingUnitTypeIndex = -1;
		house.AI_VehicleConstructionUpdate();
		return house.ProducingUnitTypeIndex;
	};

	Fill(rules.FillEarliestTeamProbability, 100);
	// 100 x 0.01 chops to 1.0; the largest draw scales to 1 - 2^-53.
	Check("teams: 100 percent, the earliest team's", pick() == 0);

	Fill(rules.FillEarliestTeamProbability, 0);
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 2);
		int const expected[] = {1, 2, 3};
		Check("teams: 0 percent, a random one of the list", pick() == expected[k]);
		Check("teams: two draws", replay.Random() == world.Scenario.Random.Random());
	}

	// 50 percent: 50 x 0.01 chops to 0.5; a draw scaled below it is one
	// under 2^30 (2^30 - 1 scales to 0.5 - 2^-61, chopped below 0.5;
	// 2^30 to 0.5 + 2^-31).
	Fill(rules.FillEarliestTeamProbability, 50);
	for (int round = 0; round < 8; ++round) {
		Randomizer replay = world.Scenario.Random;
		int const drawn = replay.RandomRanged(0, 0x7FFFFFFE);
		int expected = 0;
		if (drawn >= (1 << 30)) {
			int const list[] = {1, 2, 3};
			expected = list[replay.RandomRanged(0, 2)];
		}
		Check("teams: 50 percent, by the draw", pick() == expected);
		Check("teams: 50 percent, the draws", replay.Random() == world.Scenario.Random.Random());
	}

	// Money: with 99 credits nothing is affordable; nothing listed, the
	// earliest stays -1.
	Fill(rules.FillEarliestTeamProbability, 0);
	house.Balance = 99;
	Check("teams: nothing affordable", pick() == -1);
	Fill(rules.FillEarliestTeamProbability, 100);
	Check("teams: nothing affordable, 100 percent, -1", pick() == -1);
	house.Balance = 1000;

	// Library Delta 4 (Phobos 0.4): t2 naval. The naval choice is picked
	// first among the naval types (t2 alone), then the other among the
	// rest (t1, then t3 joining: t1, t3), each with its two draws; the
	// naval one is kept while it is not cleared.
	types[2].Naval = true;
	Fill(rules.FillEarliestTeamProbability, 0);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		(void)replay.RandomRanged(0, 0);
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 1);
		int const expected[] = {1, 3};
		Check("delta4: the other choice among the rest", pick() == expected[k]);
		CheckIs("delta4: the naval choice", Library::Delta4::Naval_Pick(&house), 2);
		Check("delta4: four draws", replay.Random() == world.Scenario.Random.Random());
	}
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 1);
		int const expected[] = {1, 3};
		Check("delta4: the naval choice kept, the other picked", pick() == expected[k]
			&& Library::Delta4::Naval_Pick(&house) == 2);
		Check("delta4: two draws", replay.Random() == world.Scenario.Random.Random());
	}
	// A vehicle being chosen: only the naval choice is made.
	Library::Delta4::Set_Naval_Pick(&house, -1);
	house.ProducingUnitTypeIndex = 1;
	house.AI_VehicleConstructionUpdate();
	Check("delta4: the naval choice beside a vehicle chosen", house.ProducingUnitTypeIndex == 1
		&& Library::Delta4::Naval_Pick(&house) == 2);
	// Delta 3: one choice among all (t1, t2, t3).
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 2);
		int const expected[] = {1, 2, 3};
		Check("delta3: one choice among all", pick() == expected[k]);
	}
	Library::Clear();
	types[2].Naval = false;

	while (TeamClass::Array.Count > before) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
}

// --- 0x65EAB0 -------------------------------------------------------------------

struct Event
{
	char What;     // 'c' made, 'q' queued, 'd' destination, 't' target, 'u' unlimbo, 'n' next
	int Plane;
	int Value;     // ScenarioInit for 'c' / 'u', the mission for 'q'
	CoordStruct At{};
	void * Pointer = nullptr;
	bool Flag = false;
};
std::vector<Event> events;
std::vector<void *> deletedPlanes;

struct SpyPlane : FakeAircraft
{
	explicit SpyPlane(int number) : Number(number) {}
	~SpyPlane() override { deletedPlanes.push_back(this); }
	void QueueMission(Mission mission, bool start) override
	{
		events.push_back(Event{'q', Number, static_cast<int>(mission), {}, nullptr, start});
	}
	bool NextMission() override
	{
		events.push_back(Event{'n', Number, 0});
		return true;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		events.push_back(Event{'d', Number, 0, {}, destination, unknown});
	}
	void SetTarget(AbstractClass * target) override
	{
		events.push_back(Event{'t', Number, 0, {}, target});
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		events.push_back(Event{'u', Number, Unsorted::ScenarioInit, coords, nullptr, facing == DirType::North});
		return Number != FailAt;
	}
	int Number;
	static inline int FailAt = -1;
};

struct SpyType : AircraftTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Owner = owner;
		if (Made >= Limit) {
			return nullptr;
		}
		SpyPlane * const plane = new SpyPlane(Made++);
		events.push_back(Event{'c', plane->Number, Unsorted::ScenarioInit});
		Planes.push_back(plane);
		return plane;
	}
	HouseClass * Owner = nullptr;
	int Made = 0;
	int Limit = 100;
	std::vector<SpyPlane *> Planes;
};

void TestSendSpyPlanes()
{
	world.Reset();
	HouseClass house;
	AircraftTypeClass unused;
	SpyType spy;
	AircraftTypeClass * types[] = {&unused, &spy};
	LentArray<AircraftTypeClass *> lent(AircraftTypeClass::Array, types, 2);
	FakeObject target;
	FakeObject destination;
	Unsorted::ScenarioInit = 0;
	house.StartingEdge = 1;

	// Two planes from the east edge. The edge cells are replayed.
	Randomizer start = world.Scenario.Random;
	int const sent = house.SendSpyPlanes(1, 2, Mission::Attack, &target, &destination);
	Randomizer after = world.Scenario.Random;
	world.Scenario.Random = start;
	CellStruct cells[2];
	CellStruct const none{0, 0};
	for (CellStruct & cell : cells) {
		// The plane's constructor draws first (TechnoClass's
		// unknown_short_3C8), then the edge cell is picked.
		(void)world.Scenario.Random.Random();
		MapClass::Instance.PickCellOnEdge(&cell, 1, none, none, 4, true, MovementZone::Normal);
	}
	Check("spy: the constructors' and the edge cells' draws only", after.Random() == world.Scenario.Random.Random());

	Check("spy: two sent", sent == 2 && spy.Made == 2 && spy.Owner == &house);
	Check("spy: six events each", events.size() == 12);
	for (int plane = 0; plane < 2 && events.size() == 12; ++plane) {
		Event const * e = &events[static_cast<std::size_t>(plane * 6)];
		Check("spy: made with ScenarioInit raised", e[0].What == 'c' && e[0].Plane == plane && e[0].Value == 1);
		Check("spy: spawned", spy.Planes[static_cast<std::size_t>(plane)]->Spawned);
		Check("spy: the mission queued, not started", e[1].What == 'q' && e[1].Value == static_cast<int>(Mission::Attack)
			&& !e[1].Flag);
		Check("spy: the destination", e[2].What == 'd' && e[2].Pointer == &destination && e[2].Flag);
		Check("spy: the target", e[3].What == 't' && e[3].Pointer == &target);
		CellStruct const & cell = cells[plane];
		Check("spy: put down at the edge cell's centre, facing north, ScenarioInit raised", e[4].What == 'u'
			&& e[4].At.X == cell.X * 256 + 128 && e[4].At.Y == cell.Y * 256 + 128 && e[4].At.Z == 0 && e[4].Flag
			&& e[4].Value == 1);
		Check("spy: started", e[5].What == 'n');
	}
	Check("spy: ScenarioInit back", Unsorted::ScenarioInit == 0);

	// No target, no destination: neither is set. An out-of-range starting
	// edge uses GetEdge (Edge, here 2).
	events.clear();
	house.StartingEdge = 7;
	house.Edge = 2;
	start = world.Scenario.Random;
	house.SendSpyPlanes(1, 1, Mission::Guard, nullptr, nullptr);
	world.Scenario.Random = start;
	(void)world.Scenario.Random.Random();
	CellStruct south;
	MapClass::Instance.PickCellOnEdge(&south, 2, none, none, 4, true, MovementZone::Normal);
	Check("spy: nothing to aim at", events.size() == 4 && events[0].What == 'c' && events[1].What == 'q'
		&& events[2].What == 'u' && events[3].What == 'n');
	Check("spy: GetEdge's edge", events.size() == 4 && events[2].At.X == south.X * 256 + 128
		&& events[2].At.Y == south.Y * 256 + 128);

	// None asked for: none made.
	events.clear();
	Check("spy: none", house.SendSpyPlanes(1, 0, Mission::Guard, nullptr, nullptr) == 0 && events.empty());

	// The type makes no more: the count so far.
	spy.Limit = spy.Made + 2;
	Check("spy: two of five made", house.SendSpyPlanes(1, 5, Mission::Guard, nullptr, nullptr) == 2);

	// A plane that cannot be put down is deleted; the answer is one less
	// than those placed (quirk).
	spy.Limit = 100;
	SpyPlane::FailAt = spy.Made + 1;
	int const failing = SpyPlane::FailAt;
	Check("spy: the second fails: 0", house.SendSpyPlanes(1, 3, Mission::Guard, nullptr, nullptr) == 0);
	Check("spy: the failed plane deleted", deletedPlanes.size() == 1
		&& deletedPlanes[0] == spy.Planes[static_cast<std::size_t>(failing)]);
	SpyPlane::FailAt = spy.Made;
	Check("spy: the first fails: -1", house.SendSpyPlanes(1, 3, Mission::Guard, nullptr, nullptr) == -1);
	SpyPlane::FailAt = -1;
	Check("spy: ScenarioInit back after the failures", Unsorted::ScenarioInit == 0);

	Check("spy: two deleted in all", deletedPlanes.size() == 2);

	// The placed planes are the test's.
	std::vector<void *> const gone = deletedPlanes;
	for (SpyPlane * plane : spy.Planes) {
		bool deletedAlready = false;
		for (void * one : gone) {
			deletedAlready = deletedAlready || one == plane;
		}
		if (!deletedAlready) {
			delete plane;
		}
	}
	events.clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestHarvester();
	TestTeams();
	TestSendSpyPlanes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
