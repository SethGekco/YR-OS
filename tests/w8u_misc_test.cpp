// VERIFIES 0x6DC420 (TacticalClass::GetSelectableCount)
// VERIFIES 0x6DC430 (TacticalClass::GetSelectable)
// VERIFIES 0x6D6170 (TacticalClass::GetTacticalCoord1)
// VERIFIES 0x6D6190 (TacticalClass::GetTacticalCoord1InView)
// VERIFIES 0x6D6AD0 (TacticalClass::GetSlopeIndexAt)
// VERIFIES 0x6DA740 (TacticalClass::UnselectAll)
// VERIFIES 0x6DA160 (TacticalClass::ClearBand)
// VERIFIES 0x6D9FC0 (TacticalClass::SetBandEnd)
// VERIFIES 0x68BCE0 (ScenarioClass::GetWaypointCell)
// VERIFIES 0x68BF50 (ScenarioClass::SetWaypoint)
// VERIFIES 0x68BD60 (ScenarioClass::ClearWaypoints)
// VERIFIES 0x68C030 (ScenarioClass::GetHouseIndex)
// VERIFIES 0x686700 (ScenarioClass::SetFileName)
// VERIFIES 0x6EF9E0 (TeamClass::IsUsable)
// VERIFIES 0x6EC370 (TeamClass::AreAllMembersInPlayfield)
// VERIFIES 0x6A4710 (SideClass::ComputeCRC)
// VERIFIES 0x74D760 (VeinholeMonsterClass::DeleteAll)
// VERIFIES 0x74EA30 (VeinholeMonsterClass::DestroyAll)
// VERIFIES 0x74CDF0 (VeinholeMonsterClass::UpdateAllVeinholes)
// Small functions of the tactical view, the scenario, teams, sides and the
// veinhole list. Expected values are worked out by hand from the
// pseudocode and the disassembly.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "map/mapclass.h"
#include "runtime/crc.h"
#include "rules/rulesclass.h"
#include "runtime/priorityqueue.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "terrain/veinholemonsterclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

void TestTactical()
{
	Board board;
	static TacticalClass tactical;
	tactical.SelectableCount = 17;
	Check("selectables: count", tactical.GetSelectableCount() == 17);
	tactical.SelectableCount = 0;
	TacticalSelectableStruct const saved = TacticalClass::TacticalSelectables[2];
	FakeObject thing;
	TacticalClass::TacticalSelectables[2].Object = &thing;
	Check("selectables: entry 2", TacticalClass::GetSelectable(2) == &thing);
	TacticalClass::TacticalSelectables[2] = saved;

	tactical.TacticalCoord1 = Point2D{300, 450};
	tactical.TacticalPos = Point2D{120, 500};
	Point2D point{-1, -1};
	tactical.GetTacticalCoord1(&point);
	Check("coord1", point.X == 300 && point.Y == 450);
	tactical.GetTacticalCoord1InView(&point);
	Check("coord1 in the view", point.X == 180 && point.Y == -50);

	board.At(3, 4).SlopeIndex = 7;
	CoordStruct const onSlope{3 * 256 + 200, 4 * 256 + 5, 900};
	CoordStruct const beside{4 * 256, 4 * 256 + 5, 0};
	Check("slope: the cell under the coordinates", tactical.GetSlopeIndexAt(&onSlope) == 7);
	Check("slope: the next cell is flat", tactical.GetSlopeIndexAt(&beside) == 0);

	// The band.
	tactical.Band = LTRBStruct{0, 0, 9, 9};
	Point2D const corner{40, 60};
	tactical.SetBandEnd(&corner);
	Check("band: no band, the corner stays", tactical.Band.Right == 9 && tactical.Band.Bottom == 9);
	tactical.Band.Left = 5;
	tactical.SetBandEnd(&corner);
	Check("band: the far corner moves", tactical.Band.Left == 5 && tactical.Band.Top == 0
		&& tactical.Band.Right == 40 && tactical.Band.Bottom == 60);
	tactical.Band = LTRBStruct{0, 3, 1, 1};
	tactical.SetBandEnd(&corner);
	Check("band: a top alone counts", tactical.Band.Right == 40 && tactical.Band.Bottom == 60);
	tactical.ClearBand();
	Check("band: cleared", tactical.Band.Left == 0 && tactical.Band.Top == 0 && tactical.Band.Right == 0
		&& tactical.Band.Bottom == 0);

	// UnselectAll.
	int const savedCommand = Game::LastSelectionCommand;
	bool const savedFlag = Game::SelectionCommandFlag;
	int const selectedBefore = ObjectClass::CurrentObjects.Count;
	Check("unselect: nothing selected to start with", selectedBefore == 0);
	FakeObject a, b, c;
	for (FakeObject * object : {&a, &b, &c}) {
		object->IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(object);
	}
	Game::LastSelectionCommand = 7;
	Game::SelectionCommandFlag = true;
	tactical.UnselectAll();
	Check("unselect: the list is empty", ObjectClass::CurrentObjects.Count == 0 && !a.IsSelected && !b.IsSelected
		&& !c.IsSelected);
	Check("unselect: the last command is forgotten", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
	Game::LastSelectionCommand = 7;
	tactical.UnselectAll();
	Check("unselect: with nothing selected the command still goes", Game::LastSelectionCommand == 0);
	Game::LastSelectionCommand = savedCommand;
	Game::SelectionCommandFlag = savedFlag;
}

void TestScenario()
{
	Board board;
	static ScenarioClass scenario;
	scenario.SetWaypoint(0, CellStruct{5, 6});
	scenario.SetWaypoint(701, CellStruct{7, 8});
	Check("waypoint: set", scenario.Waypoints[0].X == 5 && scenario.Waypoints[0].Y == 6
		&& scenario.Waypoints[701].X == 7 && scenario.Waypoints[701].Y == 8 && scenario.Waypoints[1].X == 0);
	CellClass & cell = board.At(5, 6);
	Check("waypoint: its cell", scenario.GetWaypointCell(0) == &cell);
	Check("waypoint: a cell the map lacks is the invalid cell", scenario.GetWaypointCell(701) != nullptr
		&& scenario.GetWaypointCell(701) != &cell);
	CellStruct const savedUndefined = UndefinedWaypointCell;
	UndefinedWaypointCell = CellStruct{-3, -4};
	scenario.ClearWaypoints();
	bool allCleared = true;
	for (int i = 0; i < ScenarioClass::WaypointCount; ++i) {
		if (scenario.Waypoints[i].X != -3 || scenario.Waypoints[i].Y != -4) {
			allCleared = false;
		}
	}
	Check("waypoint: all 702 cleared to the undefined cell", allCleared);
	UndefinedWaypointCell = savedUndefined;
	scenario.ClearWaypoints();

	for (int i = 0; i < 16; ++i) {
		scenario.HouseIndices[i] = 100 + i;
	}
	Check("house index: 0 and 15", scenario.GetHouseIndex(0) == 100 && scenario.GetHouseIndex(15) == 115);
	Check("house index: outside", scenario.GetHouseIndex(16) == -1 && scenario.GetHouseIndex(-1) == -1);

	scenario.SetFileName("ALL01UMD.MAP");
	Check("file name: copied", std::strcmp(scenario.FileName, "ALL01UMD.MAP") == 0);
	scenario.SetFileName(nullptr);
	Check("file name: null changes nothing", std::strcmp(scenario.FileName, "ALL01UMD.MAP") == 0);
	std::string const longName(300, 'x');
	scenario.SetFileName(longName.c_str());
	Check("file name: cut to 259 characters", std::strlen(scenario.FileName) == 259 && scenario.FileName[258] == 'x');
	scenario.SetFileName("");
	Check("file name: empty", scenario.FileName[0] == 0);
}

void TestTeam()
{
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	FakeObject object;
	object.IsAlive = true;
	object.Health = 10;
	object.InLimbo = false;
	Check("usable: null", !TeamClass::IsUsable(nullptr));
	Check("usable: alive and placed", TeamClass::IsUsable(&object));
	object.IsAlive = false;
	Check("usable: not alive", !TeamClass::IsUsable(&object));
	object.IsAlive = true;
	object.Health = 0;
	Check("usable: no health", !TeamClass::IsUsable(&object));
	object.Health = 10;
	object.InLimbo = true;
	Check("usable: in limbo", !TeamClass::IsUsable(&object));
	Unsorted::ScenarioInit = 1;
	Check("usable: in limbo during set-up", TeamClass::IsUsable(&object));
	Unsorted::ScenarioInit = savedInit;

	static TeamClass team;
	Check("playfield: no members", team.AreAllMembersInPlayfield());
	FakeFoot a, b, c;
	a.NextTeamMember = &b;
	b.NextTeamMember = &c;
	team.FirstUnit = &a;
	a.IsInPlayfield = true;
	b.IsInPlayfield = true;
	c.IsInPlayfield = true;
	Check("playfield: all in", team.AreAllMembersInPlayfield());
	c.IsInPlayfield = false;
	Check("playfield: the last one out", !team.AreAllMembersInPlayfield());
	c.IsInPlayfield = true;
	a.IsInPlayfield = false;
	Check("playfield: the first one out", !team.AreAllMembersInPlayfield());
	team.FirstUnit = nullptr;
}

void TestSide()
{
	// A type's destructor announces its death, which asks the rules: they
	// are made first, so they outlive the side at exit.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static SideClass side;
	int list[3] = {4, 5, 6};
	side.HouseTypes.Items = list;
	side.HouseTypes.Count = 3;
	CRCEngine got;
	side.ComputeCRC(got);
	// AbstractTypeClass's part, then the count as an int.
	CRCEngine want;
	side.AbstractTypeClass::ComputeCRC(want);
	want(3);
	Check("side crc: the base and the number of house types", got() == want());
	side.HouseTypes.Count = 2;
	CRCEngine fewer;
	side.ComputeCRC(fewer);
	Check("side crc: another count, another value", fewer() != want());
	side.HouseTypes.Items = nullptr;
	side.HouseTypes.Count = 0;
}

// A monster that counts its updates and tells when it is deleted.
class Monster : public Concrete<VeinholeMonsterClass>
{
public:
	explicit Monster(int * gone) : Gone(gone) {}
	~Monster() override { ++*Gone; }
	void Update() override { ++Updates; }
	int * Gone;
	int Updates = 0;
};

// A heap of its own for a monster (its destructor frees it with the
// nodes' block): `count` entries in use, room for four.
PriorityQueueClass * NewQueue(int count)
{
	PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass)));
	queue->Count = count;
	queue->Capacity = 4;
	queue->Nodes = static_cast<PriorityQueueNode **>(::operator new(5 * sizeof(PriorityQueueNode *)));
	for (int i = 0; i < 5; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->LMost = nullptr;
	queue->RMost = nullptr;
	return queue;
}

void TestVeinholes()
{
	VeinholeMonsterClass ** const savedItems = VeinholeMonsterClass::ArrayItems;
	int const savedCount = VeinholeMonsterClass::ArrayCount;
	Check("veinholes: the pair is the vector's", &VeinholeMonsterClass::ArrayItems == &VeinholeMonsterClass::Array.Items
		&& &VeinholeMonsterClass::ArrayCount == &VeinholeMonsterClass::Array.Count);
	// The destructor (0x74C9F0) looks at the 5 x 5 cells around the
	// monster: a map of empty cells (each the map's InvalidCell) and no
	// surface (both byte maps are left alone).
	std::vector<CellClass *> noCells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = noCells.data();
	int gone = 0;

	// DestroyAll: dead with an empty queue goes (and leaves the array, by
	// its destructor); dead with veins left and alive ones stay.
	Monster * const alive = new Monster(&gone);
	Monster * const deadBusy = new Monster(&gone);
	Monster * const deadDone = new Monster(&gone);
	alive->Queue = NewQueue(0);
	deadBusy->Queue = NewQueue(2);
	deadBusy->IsDead = true;
	deadDone->Queue = NewQueue(0);
	deadDone->IsDead = true;
	VeinholeMonsterClass * items[4] = {deadDone, alive, nullptr, deadBusy};
	VeinholeMonsterClass::ArrayItems = items;
	VeinholeMonsterClass::ArrayCount = 4;
	VeinholeMonsterClass::DestroyAll();
	Check("destroy all: the finished monster goes", gone == 1);
	Check("destroy all: it left the array", VeinholeMonsterClass::ArrayCount == 3 && items[0] == alive
		&& items[1] == nullptr && items[2] == deadBusy);

	// UpdateAllVeinholes: every monster is updated, then the same pass.
	Monster * const fresh = new Monster(&gone);
	fresh->Queue = NewQueue(0);
	items[0] = fresh;
	items[1] = deadBusy;
	items[2] = alive;
	VeinholeMonsterClass::ArrayCount = 3;
	VeinholeMonsterClass::UpdateAllVeinholes();
	Check("update all: every monster updated once", alive->Updates == 1 && deadBusy->Updates == 1
		&& fresh->Updates == 1 && gone == 1);
	deadBusy->Queue->Count = 0;
	VeinholeMonsterClass::UpdateAllVeinholes();
	Check("update all: the dead one goes once its queue is empty", gone == 2 && alive->Updates == 2
		&& fresh->Updates == 2);
	Check("update all: it left the array", VeinholeMonsterClass::ArrayCount == 2 && items[0] == fresh
		&& items[1] == alive);

	// DeleteAll: every monster goes and the vector is emptied. A borrowed
	// block is not freed.
	VeinholeMonsterClass::Array.IsAllocated = false;
	VeinholeMonsterClass::Array.Capacity = 4;
	VeinholeMonsterClass::DeleteAll();
	Check("delete all: both remaining monsters go", gone == 4);
	Check("delete all: the vector is emptied", VeinholeMonsterClass::Array.Count == 0
		&& VeinholeMonsterClass::Array.Capacity == 0 && !VeinholeMonsterClass::Array.IsAllocated
		&& VeinholeMonsterClass::Array.Items == items);
	// An owned block is freed.
	VeinholeMonsterClass::Array.Items = nullptr;
	Check("delete all: a block of its own", VeinholeMonsterClass::Array.SetCapacity(3)
		&& VeinholeMonsterClass::Array.IsAllocated);
	VeinholeMonsterClass::Array.Items[0] = new Monster(&gone);
	VeinholeMonsterClass::Array.Count = 1;
	VeinholeMonsterClass::DeleteAll();
	Check("delete all: the monster and the block go", gone == 5 && VeinholeMonsterClass::Array.Items == nullptr
		&& VeinholeMonsterClass::Array.Count == 0 && VeinholeMonsterClass::Array.Capacity == 0);
	VeinholeMonsterClass::DeleteAll();
	Check("delete all: nothing to delete", gone == 5);

	MapClass::Instance.Cells.Items = nullptr;
	VeinholeMonsterClass::ArrayItems = savedItems;
	VeinholeMonsterClass::ArrayCount = savedCount;
}

} // namespace

int main()
{
	TestTactical();
	TestScenario();
	TestTeam();
	TestSide();
	TestVeinholes();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
