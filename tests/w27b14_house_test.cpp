// HouseClass functions of wave 27, batch b14, on the wave 10a world.
// Expected values by hand from the disassembly:
// - 0x4FCE00 SetColorSchemeAndCredits(color, country, credits): the
//   credits into StartingCredits (+0x1DC) and Balance (+0x30C), the colour
//   into the country's ColorSchemeIndex (Type +0x34, +0xC0) and the
//   house's (+0x16054); the middle argument is not read.
// - 0x500910 GetFactoryCount(kind, naval): kind - 1 checked unsigned
//   against 0x27, then the byte table at 0x50097C (decoded from
//   re/text.dis: 0 for 1 and 0x28, 1 for 2 and 3, 2 for 6 and 7, 3 for 15
//   and 16, 4 for every other) into the jump table at 0x500968: NumShipyards
//   (+0x5388) or NumWarFactories (+0x5380) by `naval`, NumAirpads
//   (+0x5378), NumConYards (+0x5384), NumBarracks (+0x537C), else 0.
// - 0x504740 EnsurePlanningPathExists(index): a null PlanningPaths[index]
//   (+0x210) gets a fresh WaypointPathClass(index) (0x763810; a path of
//   slot 0..11 lists itself in WaypointPathClass::Array); a path there is
//   kept.
// - 0x509B20 Fire_Nuke(super): nothing without an enemy (+0x5600 -1); the
//   preferred cell (+0x54F0) unless it is the zero cell, else the cell
//   PickIonCannonTarget (0x50CBF0, PreferredTargetType 1) or
//   PickTargetByType (0x50D170, any other type) finds; nothing at the zero
//   cell, else Fire_SW (0x4FAE50) with the weapon's index in Supers (the
//   vector's slot 4) at that cell. A launch of the dominators of
//   w25m_a_house_test is seen as a radar event at its cell.
// - 0x50D5D0 ClearStartingUnits(): each of StartingUnits (+0x16C, Items
//   +0x170, Count +0x17C) freed (operator delete 0x7C8B3D) from the last
//   to the first, then the vector's Clear (slot 3), which frees its own
//   storage. The frees are recorded by a replaced operator delete.
// VERIFIES 0x4FCE00
// VERIFIES 0x500910
// VERIFIES 0x504740
// VERIFIES 0x509B20
// VERIFIES 0x50D5D0
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15a_launchprobe.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/waypointpathclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

// A fixed record (a std::vector would free while it grows).
bool recordingFrees = false;
void * frees[8];
int freeCount = 0;

} // namespace

void operator delete(void * block) noexcept
{
	if (recordingFrees && block != nullptr && freeCount < 8) {
		frees[freeCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Three houses lent to HouseClass's array (as w25m_a_house_test): 0 the
// house asking, 1 its enemy, 2 its ally.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		House[0].Allies = 1u << 2;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = nullptr;
	}
	~Houses()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		HouseClass::CurrentPlayer = nullptr;
		for (HouseClass & house : House) {
			house.Supers.Clear();
			house.Buildings.Clear();
		}
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

void Charge(SuperClass & super)
{
	super.IsPresent = true;
	super.IsReady = true;
	super.RechargeTimer.StartTime = 0;
	super.RechargeTimer.TimeLeft = 0;
}

// The house's two weapons, dominators (kind 7); the second is the one
// fired.
struct Weapons
{
	explicit Weapons(HouseClass & house)
	{
		for (int i = 0; i < 2; ++i) {
			Type[i].RechargeTime = 900;
			Type[i].Type = 7;
			Super[i].Type = &Type[i];
			Super[i].Owner = &house;
			Super[i].CustomChargeTime = -1;
			house.Supers.AddItem(&Super[i]);
		}
	}
	SuperWeaponTypeClass Type[2];
	SuperClass Super[2]{};
};

bool LastAt(W15aLaunch::Radar const & radar, std::size_t count, int x, int y)
{
	std::vector<CellStruct> const cells = radar.Cells();
	return cells.size() == count && !cells.empty() && cells.back().X == x && cells.back().Y == y;
}

// --- 0x4FCE00 ---------------------------------------------------------------

void TestColorAndCredits()
{
	Houses houses;
	HouseClass & house = houses.House[0];
	house.Type->ColorSchemeIndex = 9;
	house.Type->SideIndex = 1;
	house.ColorSchemeIndex = 4;
	house.Balance = 77;
	house.StartingCredits = 66;
	house.SetColorSchemeAndCredits(5, 3, 10000);
	Check("colour and credits: the credits twice", house.StartingCredits == 10000 && house.Balance == 10000);
	Check("colour and credits: the colour twice", house.Type->ColorSchemeIndex == 5 && house.ColorSchemeIndex == 5);
	Check("colour and credits: the country argument unread", house.Type->SideIndex == 1
		&& houses.Country[1].ColorSchemeIndex == -1 && houses.Country[3 - 1].ColorSchemeIndex == -1);
	house.SetColorSchemeAndCredits(-1, -1, -20);
	Check("colour and credits: taken as they are", house.StartingCredits == -20 && house.Balance == -20
		&& house.Type->ColorSchemeIndex == -1 && house.ColorSchemeIndex == -1);
}

// --- 0x500910 ---------------------------------------------------------------

void TestFactoryCount()
{
	Houses houses;
	HouseClass & house = houses.House[0];
	house.NumAirpads = 11;
	house.NumBarracks = 12;
	house.NumWarFactories = 13;
	house.NumConYards = 14;
	house.NumShipyards = 15;
	for (int kind = -2; kind <= 0x2A; ++kind) {
		for (bool naval : {false, true}) {
			int expected = 0;
			switch (kind) {
			case 1:
			case 0x28:
				expected = naval ? 15 : 13;
				break;
			case 2:
			case 3:
				expected = 11;
				break;
			case 6:
			case 7:
				expected = 14;
				break;
			case 15:
			case 16:
				expected = 12;
				break;
			default:
				break;
			}
			int const got = house.GetFactoryCount(static_cast<AbstractType>(kind), naval);
			if (got != expected) {
				std::printf("FAIL factory count: kind %d, naval %d: got %d, expected %d\n", kind, naval ? 1 : 0, got,
					expected);
				++failures;
			}
		}
	}
	int const big = 0x7FFFFFFF;
	Check("factory count: a large kind, 0", house.GetFactoryCount(static_cast<AbstractType>(big), true) == 0);
}

// --- 0x504740 ---------------------------------------------------------------

void TestPlanningPath()
{
	Houses houses;
	HouseClass & house = houses.House[0];
	int const listed = WaypointPathClass::Array.Count;
	house.EnsurePlanningPathExists(3);
	WaypointPathClass * const made = house.PlanningPaths[3];
	Check("planning path: made for slot 3", made != nullptr && made->WhatAmI() == static_cast<AbstractType>(51)
		&& made->Waypoints.Count == 0);
	Check("planning path: the path listed", WaypointPathClass::Array.Count == listed + 1
		&& WaypointPathClass::Array.Items[listed] == made);
	bool othersEmpty = true;
	for (int i = 0; i < 12; ++i) {
		othersEmpty = othersEmpty && (i == 3 || house.PlanningPaths[i] == nullptr);
	}
	Check("planning path: the other slots left", othersEmpty);
	house.EnsurePlanningPathExists(3);
	Check("planning path: a path there kept", house.PlanningPaths[3] == made
		&& WaypointPathClass::Array.Count == listed + 1);
	// Slot 11, the last one.
	house.EnsurePlanningPathExists(11);
	Check("planning path: slot 11", house.PlanningPaths[11] != nullptr && house.PlanningPaths[11] != made
		&& WaypointPathClass::Array.Count == listed + 2);
	delete house.PlanningPaths[11];
	delete made;
	house.PlanningPaths[11] = nullptr;
	house.PlanningPaths[3] = nullptr;
}

// --- 0x509B20 ---------------------------------------------------------------

struct Leader : FakeUnit
{
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		(void)coords;
		(void)onlyTargetHouseEnemy;
		++Asked;
		Threat = threat;
		return Answer;
	}
	int Asked = 0;
	unsigned Threat = 0;
	AbstractClass * Answer = nullptr;
};

void TestNuke()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	Weapons weapons(house);
	W15aLaunch::Radar radar;

	// No enemy: nothing, the preferred cell set or not.
	house.EnemyHouseIndex = -1;
	house.PreferredTargetCell = CellStruct{6, 7};
	Charge(weapons.Super[1]);
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: no enemy, nothing", radar.Cells().empty() && weapons.Super[1].IsReady);

	// The preferred cell.
	house.EnemyHouseIndex = 1;
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: at the preferred cell", LastAt(radar, 1, 6, 7) && W15aLaunch::Spent(weapons.Super[1]));
	Check("nuke: the first weapon left", weapons.Super[0].IsReady == false && weapons.Super[0].IsPresent == false);

	// A preferred cell with X 0 only is not the zero cell.
	Charge(weapons.Super[1]);
	house.PreferredTargetCell = CellStruct{0, 5};
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: (0, 5) is a cell", LastAt(radar, 2, 0, 5) && W15aLaunch::Spent(weapons.Super[1]));

	// The zero cell: the type's search. A team of the house whose leader
	// finds a target at (5, 6).
	static UnitTypeClass type;
	Leader leader;
	leader.Type = &type;
	leader.NextTeamMember = nullptr;
	leader.Location = CoordStruct{1000, 2000, 0};
	FakeObject target;
	target.Location = CoordStruct{5 * 256 + 10, 6 * 256 + 200, 0};
	leader.Answer = &target;
	TeamClass team;
	team.Owner = &house;
	team.FirstUnit = &leader;
	int const teams = TeamClass::Array.Count;
	TeamClass::Array.AddItem(&team);

	house.PreferredTargetCell = CellStruct{0, 0};
	house.PreferredTargetType = 2;
	Charge(weapons.Super[1]);
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: by type 2, the leader asked (threat 0x20)", leader.Asked == 1 && leader.Threat == 0x20);
	Check("nuke: by type 2, at the target's cell", LastAt(radar, 3, 5, 6) && W15aLaunch::Spent(weapons.Super[1]));
	Check("nuke: the preferred cell left zero", house.PreferredTargetCell.X == 0 && house.PreferredTargetCell.Y == 0);

	// Nothing found: nothing fired.
	leader.Answer = nullptr;
	Charge(weapons.Super[1]);
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: by type, nothing found, nothing fired", leader.Asked == 2 && radar.Cells().size() == 3
		&& weapons.Super[1].IsReady);

	// Type 1: the ion cannon's search, not the leader's.
	leader.Answer = &target;
	house.PreferredTargetType = 1;
	house.Fire_Nuke(&weapons.Super[1]);
	Check("nuke: type 1 is not the type search", leader.Asked == 2 && radar.Cells().size() == 3
		&& weapons.Super[1].IsReady);

	while (TeamClass::Array.Count > teams) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
	team.FirstUnit = nullptr;
}

// --- 0x50D5D0 ---------------------------------------------------------------

void TestClearStartingUnits()
{
	Houses houses;
	HouseClass & house = houses.House[0];
	StartingTechnoStruct * entries[3];
	for (int i = 0; i < 3; ++i) {
		entries[i] = new StartingTechnoStruct{nullptr, CellStruct{static_cast<short>(i), 1}};
		house.StartingUnits.AddItem(entries[i]);
	}
	void * const storage = house.StartingUnits.Items;
	freeCount = 0;
	recordingFrees = true;
	house.ClearStartingUnits();
	recordingFrees = false;
	Check("starting units: each freed, the last first, then the vector's storage", freeCount == 4
		&& frees[0] == entries[2] && frees[1] == entries[1] && frees[2] == entries[0] && frees[3] == storage);
	Check("starting units: the vector cleared", house.StartingUnits.Count == 0 && house.StartingUnits.Items == nullptr
		&& house.StartingUnits.Capacity == 0);
	// None: only the vector's clear (nothing of its own to free).
	freeCount = 0;
	recordingFrees = true;
	house.ClearStartingUnits();
	recordingFrees = false;
	Check("starting units: none, nothing freed", freeCount == 0 && house.StartingUnits.Count == 0);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	TestColorAndCredits();
	TestFactoryCount();
	TestPlanningPath();
	TestNuke();
	TestClearStartingUnits();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
