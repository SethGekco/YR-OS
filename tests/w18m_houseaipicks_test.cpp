// HouseClass: the infantry and the aircraft a computer house builds next
// (wave 18b, middle range). Both are the vehicle pick's second half (teams'
// missing members, recruitable objects, the list and the earliest team;
// tests/w14m_houseunits_test.cpp) over their own kind, arrays and field.
// Expected values by hand from the disassembly; random picks are replayed
// on a copy of the scenario's Randomizer.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/fixes.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A country lent to HouseTypeClass's array and a computer house of it.
struct Country
{
	Country()
	{
		std::strcpy(Type.ID, "Alpha");
		std::strcpy(Type.Name, "Alpha");
		std::strcpy(Type.ParentCountry, "Alpha");
		Type.ArrayIndex = 0;
		Items[0] = &Type;
		SavedItems = HouseTypeClass::ArrayItems;
		SavedCount = HouseTypeClass::ArrayCount;
		HouseTypeClass::ArrayItems = Items;
		HouseTypeClass::ArrayCount = 1;
		House.Type = &Type;
		House.ArrayIndex = 0;
		House.AIDifficulty = 1;
		House.Balance = 1000;
		House.TechLevel = 1;
	}
	~Country()
	{
		HouseTypeClass::ArrayItems = SavedItems;
		HouseTypeClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Type;
	HouseTypeClass * Items[1];
	HouseTypeClass ** SavedItems;
	int SavedCount;
	HouseClass House;
};

template<class Type>
void Buildable(Type & type, int index)
{
	type.OwnerFlags = 1u;
	type.RequiredHouses = 0xFFFFFFFFu;
	type.ForbiddenHouses = 0xFFFFFFFFu;
	type.AIBasePlanningSide = -1;
	type.TechLevel = 0;
	type.Cost = 100;
	type.ArrayIndex = index;
}

void Fill(DynamicVectorClass<int> & vector, int value)
{
	vector.Clear();
	for (int difficulty = 0; difficulty < 3; ++difficulty) {
		vector.AddItem(value);
	}
}

// Adds teams to TeamClass::Array for the life of the object.
struct Teams
{
	explicit Teams(std::initializer_list<TeamClass *> teams) : Before(TeamClass::Array.Count)
	{
		for (TeamClass * team : teams) {
			TeamClass::Array.AddItem(team);
		}
	}
	~Teams()
	{
		while (TeamClass::Array.Count > Before) {
			TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
		}
	}
	int Before;
};

// --- 0x4FEEE0: the infantry ---------------------------------------------------

void TestInfantry()
{
	world.Reset();
	Country country;
	HouseClass & house = country.House;
	HouseClass other;
	RulesClass & rules = world.Rules;

	// Six infantry types: i3 costs more than the house has, i4 may not be
	// built.
	static InfantryTypeClass types[6];
	InfantryTypeClass * items[6];
	for (int i = 0; i < 6; ++i) {
		Buildable(types[i], i);
		items[i] = &types[i];
	}
	types[3].Cost = 5000;
	types[4].Unbuildable = true;
	static UnitTypeClass tank; // index 0 too: a vehicle the infantry pick does not count
	Buildable(tank, 0);

	// The house's objects (constructed before the array is lent: the
	// constructors add them to the real array, the destructors take them
	// off after it is given back).
	FakeInfantry spare, limbo, theirs;
	spare.Type = &types[2];
	spare.Owner = &house;
	spare.RecruitableA = true;
	spare.InLimbo = false;
	limbo.Type = &types[5];
	limbo.Owner = &house;
	limbo.RecruitableA = true;
	limbo.InLimbo = true;
	theirs.Type = &types[1];
	theirs.Owner = &other;
	theirs.RecruitableA = true;
	theirs.InLimbo = false;

	LentArray<InfantryTypeClass *> lentTypes(InfantryTypeClass::Array, items, 6);
	InfantryClass * soldiers[] = {&spare, nullptr, &limbo, &theirs};
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, soldiers, 4);

	TaskForceClass big;
	big.CountEntries = 6;
	big.Entries[0] = TaskForceEntryStruct{2, &types[1]};
	big.Entries[1] = TaskForceEntryStruct{1, &types[2]};
	big.Entries[2] = TaskForceEntryStruct{1, &types[3]};
	big.Entries[3] = TaskForceEntryStruct{1, &types[4]};
	big.Entries[4] = TaskForceEntryStruct{1, &types[5]};
	big.Entries[5] = TaskForceEntryStruct{3, &tank};
	TaskForceClass small;
	small.CountEntries = 1;
	small.Entries[0] = TaskForceEntryStruct{1, &types[0]};
	TaskForceClass many;
	many.CountEntries = 1;
	many.Entries[0] = TaskForceEntryStruct{3, &types[0]};

	TeamTypeClass bigType, smallType, manyType;
	bigType.TaskForce = &big;
	smallType.TaskForce = &small;
	manyType.TaskForce = &many;

	TeamClass first;    // frame 50: i1 x2, i2, i3, i4, i5 and three tanks
	first.Type = &bigType;
	first.Owner = &house;
	first.CreationFrame = 50;
	TeamClass earliest; // frame 20: i0
	earliest.Type = &smallType;
	earliest.Owner = &house;
	earliest.CreationFrame = 20;
	TeamClass foreign;  // another house's: not counted
	foreign.Type = &manyType;
	foreign.Owner = &other;
	foreign.CreationFrame = 5;
	TeamClass forced;   // forced active, not reinforcing: not counted
	forced.Type = &manyType;
	forced.Owner = &house;
	forced.CreationFrame = 1;
	forced.IsForcedActive = true;
	Teams teams{&first, &earliest, &foreign, &forced, nullptr};

	// Wanted: i0 1 (frame 20), i1 2 (another house's soldier does not
	// count), i2 1 - 1 (the spare soldier) = 0, i3 1 (too dear), i4 1
	// (unbuildable), i5 1 (its soldier is in limbo); the tanks are
	// vehicles. The list: i0, then i1 starts it again (2 > 1), i5 joins
	// though wanted less (quirk): i1, i5. The earliest team's: i0.
	auto pick = [&] {
		house.ProducingInfantryTypeIndex = -1;
		int const frames = house.AI_InfantryConstructionUpdate();
		return frames == 15 ? house.ProducingInfantryTypeIndex : -100;
	};

	// Already chosen: nothing changes, nothing drawn.
	Fill(rules.FillEarliestTeamProbability, 100);
	house.ProducingInfantryTypeIndex = 4;
	{
		Randomizer before = world.Scenario.Random;
		Check("infantry: 15 frames", house.AI_InfantryConstructionUpdate() == 15);
		Check("infantry: a choice made stays, nothing drawn", house.ProducingInfantryTypeIndex == 4
			&& before.Random() == world.Scenario.Random.Random());
	}

	// 100 x 0.01 chops to 1.0; the largest draw scales to 1 - 2^-53.
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		Check("infantry: 100 percent, the earliest team's", pick() == 0);
		Check("infantry: 100 percent, one draw", replay.Random() == world.Scenario.Random.Random());
	}

	Fill(rules.FillEarliestTeamProbability, 0);
	for (int round = 0; round < 4; ++round) {
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 1);
		int const expected[] = {1, 5};
		Check("infantry: 0 percent, a random one of the list", pick() == expected[k]);
		Check("infantry: 0 percent, two draws", replay.Random() == world.Scenario.Random.Random());
	}

	// The spare soldier joins a team: no longer recruitable, i2 wanted 1
	// and joins the list after i1 (quirk again): i1, i2, i5.
	spare.RecruitableA = false;
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 2);
		int const expected[] = {1, 2, 5};
		Check("infantry: no spare soldier, i2 listed", pick() == expected[k]);
	}
	spare.RecruitableA = true;

	// Money: with 99 credits nothing is affordable: nothing listed, the
	// field keeps its -1 (one draw); at 100 percent the earliest is -1.
	house.Balance = 99;
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		Check("infantry: nothing affordable", pick() == -1);
		Check("infantry: nothing affordable, one draw", replay.Random() == world.Scenario.Random.Random());
	}
	Fill(rules.FillEarliestTeamProbability, 100);
	Check("infantry: nothing affordable, 100 percent, -1", pick() == -1);
	house.Balance = 1000;

	// The aircraft pick does not look at infantry: nothing wanted, the
	// field stays.
	Fill(rules.FillEarliestTeamProbability, 0);
	{
		AircraftTypeClass * none[1] = {nullptr};
		LentArray<AircraftTypeClass *> lentPlanes(AircraftTypeClass::Array, none, 0);
		house.ProducingAircraftTypeIndex = -1;
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		Check("infantry: the aircraft pick, 15", house.AI_AircraftConstructionUpdate() == 15);
		Check("infantry: the aircraft pick finds nothing", house.ProducingAircraftTypeIndex == -1
			&& replay.Random() == world.Scenario.Random.Random());
	}
	rules.FillEarliestTeamProbability.Clear();
}

// --- 0x4FF210: the aircraft ---------------------------------------------------

void TestAircraft()
{
	world.Reset();
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;

	// Three aircraft types (a2 costs more than the house has) and a
	// soldier type of index 0 the aircraft pick does not count.
	static AircraftTypeClass types[3];
	AircraftTypeClass * items[3];
	for (int i = 0; i < 3; ++i) {
		Buildable(types[i], i);
		items[i] = &types[i];
	}
	types[2].Cost = 5000;
	static InfantryTypeClass rifle;
	Buildable(rifle, 0);

	FakeAircraft spare, busy;
	spare.Type = &types[0];
	spare.Owner = &house;
	spare.RecruitableA = true;
	spare.InLimbo = false;
	busy.Type = &types[1];
	busy.Owner = &house;
	busy.RecruitableA = false; // not recruitable: does not count
	busy.InLimbo = false;

	LentArray<AircraftTypeClass *> lentTypes(AircraftTypeClass::Array, items, 3);
	AircraftClass * planes[] = {&spare, &busy};
	LentArray<AircraftClass *> lentPlanes(AircraftClass::Array, planes, 2);

	TaskForceClass wing;
	wing.CountEntries = 4;
	wing.Entries[0] = TaskForceEntryStruct{2, &types[0]};
	wing.Entries[1] = TaskForceEntryStruct{1, &types[1]};
	wing.Entries[2] = TaskForceEntryStruct{1, &types[2]};
	wing.Entries[3] = TaskForceEntryStruct{4, &rifle};
	TaskForceClass pair;
	pair.CountEntries = 1;
	pair.Entries[0] = TaskForceEntryStruct{1, &types[1]};

	TeamTypeClass wingType, pairType;
	wingType.TaskForce = &wing;
	pairType.TaskForce = &pair;
	pairType.Reinforce = true;

	TeamClass early;       // frame 30: a0 x2, a1, a2 and four soldiers
	early.Type = &wingType;
	early.Owner = &house;
	early.CreationFrame = 30;
	TeamClass reinforcing; // frame 10, formed but reinforcing, not at full strength: a1
	reinforcing.Type = &pairType;
	reinforcing.Owner = &house;
	reinforcing.CreationFrame = 10;
	reinforcing.IsForcedActive = true;
	reinforcing.IsHasBeen = true;
	TeamClass full;        // reinforcing at full strength, formed: not counted
	full.Type = &pairType;
	full.Owner = &house;
	full.CreationFrame = 1;
	full.IsForcedActive = true;
	full.IsHasBeen = true;
	full.IsFullStrength = true;
	Teams teams{&early, &reinforcing, &full};

	// Wanted: a0 2 - 1 (the spare plane) = 1 (frame 30), a1 2 (frame 10),
	// a2 1 (too dear). The list: a0, then a1 starts it again: a1. The
	// earliest team's: a1 (frame 10 before 30).
	auto pick = [&] {
		house.ProducingAircraftTypeIndex = -1;
		int const frames = house.AI_AircraftConstructionUpdate();
		return frames == 15 ? house.ProducingAircraftTypeIndex : -100;
	};

	house.ProducingAircraftTypeIndex = 2;
	{
		Randomizer before = world.Scenario.Random;
		Check("aircraft: 15 frames", house.AI_AircraftConstructionUpdate() == 15);
		Check("aircraft: a choice made stays, nothing drawn", house.ProducingAircraftTypeIndex == 2
			&& before.Random() == world.Scenario.Random.Random());
	}

	Fill(rules.FillEarliestTeamProbability, 100);
	Check("aircraft: 100 percent, the earliest team's", pick() == 1);
	Fill(rules.FillEarliestTeamProbability, 0);
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE); // a 0 .. 0 pick draws nothing
		Check("aircraft: 0 percent, the list's one", pick() == 1);
		Check("aircraft: 0 percent, one draw", replay.Random() == world.Scenario.Random.Random());
	}

	// The reinforcing team now at full strength: a1 wanted 1 (frame 30);
	// the list a0, a1 (neither wanted more); the earliest a0 (both frame
	// 30, the first kept).
	reinforcing.IsFullStrength = true;
	Fill(rules.FillEarliestTeamProbability, 100);
	Check("aircraft: full strength, the earliest is the first of frame 30", pick() == 0);
	Fill(rules.FillEarliestTeamProbability, 0);
	{
		Randomizer replay = world.Scenario.Random;
		(void)replay.RandomRanged(0, 0x7FFFFFFE);
		int const k = replay.RandomRanged(0, 1);
		Check("aircraft: full strength, a random one of a0, a1", pick() == k);
	}

	// 50 percent at difficulty 2 only (the entry read by AIDifficulty),
	// still at full strength: 50 x 0.01 chops to 0.5; a draw scaled below
	// it is one under 2^30 (2^30 - 1 scales to 0.5 - 2^-61, chopped below
	// 0.5; 2^30 to 0.5 + 2^-31) and takes the earliest, a0; otherwise a
	// random one of a0, a1.
	rules.FillEarliestTeamProbability.Items[2] = 50;
	house.AIDifficulty = 2;
	int earliestTaken = 0;
	for (int round = 0; round < 12; ++round) {
		Randomizer replay = world.Scenario.Random;
		int const drawn = replay.RandomRanged(0, 0x7FFFFFFE);
		int expected = 0;
		if (drawn >= (1 << 30)) {
			expected = replay.RandomRanged(0, 1);
		} else {
			++earliestTaken;
		}
		Check("aircraft: 50 percent by the difficulty, by the draw", pick() == expected);
		Check("aircraft: 50 percent, the draws", replay.Random() == world.Scenario.Random.Random());
	}
	std::printf("aircraft: the earliest taken %d of 12 rounds\n", earliestTaken);
	reinforcing.IsFullStrength = false;
	house.AIDifficulty = 1;
	rules.FillEarliestTeamProbability.Clear();
}

// --- past the 100 entries of the tables ---------------------------------------

// 102 infantry types, every one buildable and affordable, no team. The
// executable reads the counts of types 100 and 101 from the earliest
// frames of types 0 and 1 (0x7FFFFFFF: no team wants them) and lists both;
// the earliest frame of type 100 is the list's first entry (100), so the
// earliest team's type is 100. Under Fixes neither is counted: nothing
// listed, no earliest type.
void TestInfantryPast100()
{
	world.Reset();
	Country country;
	HouseClass & house = country.House;
	RulesClass & rules = world.Rules;
	static InfantryTypeClass types[102];
	static InfantryTypeClass * items[102];
	for (int i = 0; i < 102; ++i) {
		Buildable(types[i], i);
		items[i] = &types[i];
	}
	LentArray<InfantryTypeClass *> lentTypes(InfantryTypeClass::Array, items, 102);
	LentArray<InfantryClass *> lentSoldiers(InfantryClass::Array, nullptr, 0);
	auto pick = [&] {
		house.ProducingInfantryTypeIndex = -1;
		int const frames = house.AI_InfantryConstructionUpdate();
		return frames == 15 ? house.ProducingInfantryTypeIndex : -100;
	};
	Fill(rules.FillEarliestTeamProbability, 100);
	Check("past 100: 100 percent, the earliest", pick() == (Fixes::Enabled ? -1 : 100));
	Fill(rules.FillEarliestTeamProbability, 0);
	Randomizer replay = world.Scenario.Random;
	(void)replay.RandomRanged(0, 0x7FFFFFFE);
	int const k = Fixes::Enabled ? 0 : replay.RandomRanged(0, 1);
	Check("past 100: 0 percent, one of the two listed", pick() == (Fixes::Enabled ? -1 : 100 + k));
	Check("past 100: the draws", replay.Random() == world.Scenario.Random.Random());
	rules.FillEarliestTeamProbability.Clear();
}

} // namespace

// VERIFIES 0x4FEEE0
// VERIFIES 0x4FF210
int main()
{
	RulesToTheEnd(); // aircraft and infantry types die announcing themselves to the rules (0x41CFE0, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestInfantry();
	TestAircraft();
	TestInfantryPast100();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
