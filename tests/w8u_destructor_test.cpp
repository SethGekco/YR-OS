// VERIFIES 0x6F4500 (TechnoClass::~TechnoClass)
// VERIFIES 0x7106E0 (TechnoClass::~TechnoClass, deleting)
// VERIFIES 0x6B0AE0 (SlaveManagerClass::Killed)
// VERIFIES 0x41BF90 (TechnoClass::Cheer)
// VERIFIES 0x6D6590 (TacticalClass::CoordsToCell)
// VERIFIES 0x6DA380 (TacticalClass::GetObjectAt)
// The TechnoClass destructor with what it calls, and the two screen
// lookups of the tactical view. Expected values are worked out by hand
// from the pseudocode and the disassembly (the arithmetic is written out
// beside each case).
#include "fakes.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "spawn/slavemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "temporal/temporalclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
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

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(48)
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

int IndexIn(DynamicVectorClass<AbstractClass *> const & list, AbstractClass * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return i;
		}
	}
	return -1;
}

void TestDestructor()
{
	static PlainTechnoType type;
	Check("destructor: the house list is the notification's",
		&TechnoClass::NotifyInvalidHouse == &PointerExpiredNotification::NotifyInvalidHouse.Array);

	FakeAnim behind;
	FakeAnim deploying;
	static FakeTechno stranger;
	stranger.TypePtr = &type;
	int const technos = TechnoClass::Array.Count;
	int const listeners = TechnoClass::NotifyInvalidHouse.Count;
	AirstrikeClass * const foreign = new AirstrikeClass(&stranger);
	int const temporals = TemporalClass::Array.Count;
	int const strikes = AirstrikeClass::Array.Count;
	std::uintptr_t firstAddress = 0;
	{
		FakeTechno first;
		FakeTechno second;
		firstAddress = reinterpret_cast<std::uintptr_t>(&first);
		Check("destructor: both are listed", TechnoClass::Array.Count == technos + 2
			&& TechnoClass::NotifyInvalidHouse.Count == listeners + 2);
		Check("destructor: both hear of houses", IndexIn(TechnoClass::NotifyInvalidHouse, &first) != -1
			&& IndexIn(TechnoClass::NotifyInvalidHouse, &second) != -1);
		first.TypePtr = &type;
		second.TypePtr = &type;

		// What the first one owns.
		first.TemporalImUsing = new TemporalClass(&first);
		first.Airstrike = new AirstrikeClass(&first);
		first.BehindAnim = &behind;
		first.DeployAnim = &deploying;
		first.PlanningToken = new PlanningTokenClass(&first);
		SlaveManagerClass * const slaves = new SlaveManagerClass{};
		first.SlaveManager = slaves;
		static HouseClass house;
		first.Owner = &house;
		// The second is only attached to another's air strike.
		second.Airstrike = foreign;
		Check("destructor: owned things exist", TemporalClass::Array.Count == temporals + 1
			&& AirstrikeClass::Array.Count == strikes + 1);
		// `second` goes first (declared last).
	}
	Check("destructor: both left the techno list", TechnoClass::Array.Count == technos);
	bool listed = false;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		if (reinterpret_cast<std::uintptr_t>(TechnoClass::Array.Items[i]) == firstAddress) {
			listed = true;
		}
	}
	Check("destructor: the first is no longer listed", !listed);
	Check("destructor: both left the house list", TechnoClass::NotifyInvalidHouse.Count == listeners);
	Check("destructor: the temporal weapon is deleted", TemporalClass::Array.Count == temporals);
	Check("destructor: the owned air strike is deleted, the other stays", AirstrikeClass::Array.Count == strikes
		&& AirstrikeClass::Array.FindItemIndex(foreign) != -1);
	Check("destructor: the animations are told to go", behind.UnInits == 1 && deploying.UnInits == 1);
	delete foreign;

	// The deleting form.
	FakeTechno * const heap = new FakeTechno;
	Check("deleting: listed", TechnoClass::Array.Count == technos + 1);
	delete heap;
	Check("deleting: gone", TechnoClass::Array.Count == technos);

	// Slot 226 does nothing for a techno.
	FakeTechno quiet;
	quiet.Cheer(true);
	quiet.Cheer(false);
	Check("cheer: nothing changes", quiet.CurrentMission == Mission::None && quiet.TargetsSet == 0);
}

void TestKilled()
{
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	RulesClass * const savedRules = RulesClass::Instance;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Check("rules: no slaves-free sound by default", rules.SlavesFreeSound == -1);
	Unsorted::ScenarioInit = 0;
	HouseClass::ArrayCount = 0;

	static HouseClass killerHouse;
	static HouseClass otherHouse;
	FakeTechno owner;
	FakeTechno killer;
	killer.Owner = &killerHouse;
	// A slave whose death's statistics are only counted: the fakes have no
	// type and no owner, which RegisterDestruction (0x702D40) reads
	// unchecked (FIX RegisterDestructionNoType, VictimNoOwner).
	struct Slave : FakeInfantry
	{
		void RegisterDestruction(TechnoClass *) override { ++Destructions; }
		int Destructions = 0;
	};
	Slave placed;
	Slave inLimbo;
	Slave last;
	placed.InLimbo = false;
	last.InLimbo = false;
	inLimbo.InLimbo = true;
	SlaveControl nodes[4] = {};
	nodes[0].Slave = &placed;
	nodes[1].Slave = &inLimbo;
	nodes[2].Slave = nullptr;
	nodes[3].Slave = &last;
	SlaveControl * list[4] = {&nodes[0], &nodes[1], &nodes[2], &nodes[3]};
	SlaveManagerClass manager{};
	LentNodes lentManager(manager.SlaveNodes);
	manager.SlaveNodes.Items = list;
	manager.SlaveNodes.Count = 4;
	auto const arm = [&]() {
		for (FakeInfantry * slave : {&placed, &inLimbo, &last}) {
			slave->SlaveOwner = &owner;
			slave->CurrentMission = Mission::Harvest;
			slave->TargetsSet = 0;
			slave->UnInits = 0;
		}
		manager.Owner = &owner;
	};

	// No owner: nothing at all.
	arm();
	manager.Owner = nullptr;
	Game::IsActive = true;
	manager.Killed(&killer, nullptr);
	Check("killed: without an owner nothing", placed.SlaveOwner == &owner && placed.TargetsSet == 0);

	// Outside a running game the slaves are left alone, the owner is
	// forgotten.
	arm();
	Game::IsActive = false;
	manager.Killed(&killer, nullptr);
	Check("killed: no game, slaves untouched", placed.SlaveOwner == &owner && inLimbo.UnInits == 0
		&& placed.TargetsSet == 0);
	Check("killed: the owner is forgotten", manager.Owner == nullptr);

	// A killer: placed slaves are freed (they guard: target dropped,
	// mission Guard), the one in limbo goes away.
	arm();
	Game::IsActive = true;
	manager.Killed(&killer, nullptr);
	Check("killed: every slave loses its owner", placed.SlaveOwner == nullptr && inLimbo.SlaveOwner == nullptr
		&& last.SlaveOwner == nullptr);
	Check("killed: the placed ones guard", placed.TargetsSet == 1 && placed.CurrentMission == Mission::Guard
		&& last.TargetsSet == 1 && last.CurrentMission == Mission::Guard);
	Check("killed: the one in limbo goes away", inLimbo.UnInits == 1 && inLimbo.TargetsSet == 0
		&& inLimbo.CurrentMission == Mission::Harvest && inLimbo.Destructions == 1);
	Check("killed: the owner is forgotten again", manager.Owner == nullptr);

	// No killer, no house and no civilian house: the slaves take damage
	// instead (slot 91) and do not guard.
	arm();
	manager.Killed(nullptr, nullptr);
	Check("killed: nobody to go to", placed.SlaveOwner == nullptr && placed.TargetsSet == 0
		&& placed.CurrentMission == Mission::Harvest && inLimbo.UnInits == 1);

	// No killer but a house.
	arm();
	manager.Killed(nullptr, &otherHouse);
	Check("killed: by a house", placed.TargetsSet == 1 && placed.CurrentMission == Mission::Guard);

	// No killer and no house: the first house of the Civilian side. With
	// no sides the lookup answers -1, which a house type without a side
	// matches.
	static HouseTypeClass neutralType;
	static HouseTypeClass sovietType;
	static HouseClass soviet;
	static HouseClass neutral;
	sovietType.SideIndex = 1;
	Check("house type: no side by default", neutralType.SideIndex == -1);
	soviet.Type = &sovietType;
	neutral.Type = &neutralType;
	static HouseClass * houses[2] = {&soviet, &neutral};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	arm();
	rules.SlavesFreeSound = 5; // no such sound: nothing plays
	manager.Killed(nullptr, nullptr);
	Check("killed: to the civilians", placed.TargetsSet == 1 && placed.CurrentMission == Mission::Guard);
	// Only a house of another side: nobody again.
	HouseClass::ArrayCount = 1;
	arm();
	manager.Killed(nullptr, nullptr);
	Check("killed: no civilian house", placed.TargetsSet == 0 && placed.CurrentMission == Mission::Harvest);
	rules.SlavesFreeSound = -1;

	for (FakeInfantry * slave : {&placed, &inLimbo, &last}) {
		slave->SlaveOwner = nullptr;
	}
	manager.SlaveNodes.Items = nullptr;
	manager.SlaveNodes.Count = 0;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	RulesClass::Instance = savedRules;
	Unsorted::ScenarioInit = savedInit;
	Game::IsActive = savedActive;
}

// Eight leptons to the pixel in X and in Y: screen position (x, y) is
// lepton (8x, 8y), 32 pixels to the cell.
void SetMatrix(TacticalClass & tactical)
{
	for (auto & row : tactical.IsoTransformMatrix.row) {
		for (float & value : row) {
			value = 0.0f;
		}
	}
	tactical.IsoTransformMatrix.row[0][0] = 8.0f;
	tactical.IsoTransformMatrix.row[1][1] = 8.0f;
}

bool CellIs(TacticalClass const & tactical, int x, int y, int expectedX, int expectedY)
{
	Point2D const client{x, y};
	CellStruct cell{-9, -9};
	CellStruct const * const answered = tactical.CoordsToCell(&cell, &client);
	return answered == &cell && cell.X == expectedX && cell.Y == expectedY;
}

void TestCoordsToCell()
{
	Board board;
	static TacticalClass tactical;
	SetMatrix(tactical);
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct(0, 0, 800, 600);
	tactical.TacticalPos = Point2D{0, 0};

	// Flat ground: (40, 80) is lepton (320, 640), cell (1, 2); no row below
	// it lifts back to it.
	Check("cell: flat ground", CellIs(tactical, 40, 80, 1, 2));
	// The view's corner comes off and the camera position goes on:
	// (45, 93) - (10, 20) + (5, 7) = (40, 80).
	DSurface::ViewBounds = RectangleStruct(10, 20, 800, 600);
	tactical.TacticalPos = Point2D{5, 7};
	Check("cell: view corner and camera", CellIs(tactical, 45, 93, 1, 2));
	DSurface::ViewBounds = RectangleStruct(0, 0, 800, 600);
	tactical.TacticalPos = Point2D{0, 0};

	// Cell (1, 5) covers rows 160..191. Ten levels up it is drawn 150 rows
	// higher: row 191 shows at 41, at or above 80: that cell.
	board.At(1, 5).Level = 10;
	Check("cell: a high cell in front", CellIs(tactical, 40, 80, 1, 5));
	// Seven levels: row 185 shows at 80.
	board.At(1, 5).Level = 7;
	Check("cell: seven levels reach", CellIs(tactical, 40, 80, 1, 5));
	// Five levels: its nearest row 160 shows at 85, below 80.
	board.At(1, 5).Level = 5;
	Check("cell: five levels do not", CellIs(tactical, 40, 80, 1, 2));
	board.At(1, 5).Level = 0;

	// A bridge head at (1, 5) running east-west (flag 0x800 clear). Its
	// corner (256, 1280) is at screen (7680 - 38400) / 256 = -120,
	// (3840 + 19200) / 256 = 90.
	board.At(1, 5).Flags = 0x100;
	// Position row 120: the corner (90) is not below it, and the cell
	// south is no bridge head and level with it: the cell south.
	Check("cell: beside a bridge", CellIs(tactical, 40, 120, 1, 6));
	// Position row 80: above the corner. The west end (the cell west is
	// no bridge head): 40 + 120 = 160 across, -10 down: 80 - 10 = 70 is
	// more than 15, so the cell counts 60 rows higher: row 160 shows at
	// 100, still below 80. The flat answer.
	Check("cell: above a bridge end", CellIs(tactical, 40, 80, 1, 2));
	// With the cell south a bridge head too, and position row 100: the
	// south cell's corner (256, 1536) is at row (3840 + 23040) / 256 = 105,
	// below the position, and 60 rows up its rows 192..223 show at
	// 132..163; then (1, 5), whose corner 90 is above the position: not
	// beside-south any more (that cell is a bridge head), but its east
	// end: the cell east.
	board.At(1, 6).Flags = 0x100;
	Check("cell: the bridge's east end", CellIs(tactical, 40, 100, 2, 5));
	board.At(1, 6).Flags = 0;

	// The middle of a bridge two levels up: bridge heads west and east,
	// the cell south more than a level lower. Corner row 90 - 30 = 60 is
	// above position row 80 but nothing is beside it; no end, so 60 rows
	// higher: row 170 shows at 170 - 30 - 60 = 80.
	board.At(1, 5).Level = 2;
	board.At(0, 5).Flags = 0x100;
	board.At(2, 5).Flags = 0x100;
	Check("cell: on the bridge", CellIs(tactical, 40, 80, 1, 5));
	// Without the bridge flag the two levels alone do not reach (row 160
	// shows at 130).
	board.At(1, 5).Flags = 0;
	Check("cell: two levels of plain ground", CellIs(tactical, 40, 80, 1, 2));
	board.At(1, 5).Level = 0;
	board.At(0, 5).Flags = 0;
	board.At(2, 5).Flags = 0;

	// A bridge running north-south (flag 0x800): the cell south is no
	// bridge head, so below the corner the answer is the cell south.
	board.At(1, 5).Flags = 0x900;
	Check("cell: the south end of a bridge", CellIs(tactical, 40, 120, 1, 6));
	// Above the corner, the north end: -10 down less 160 / 2 across is not
	// more than 15, so nothing is added.
	Check("cell: above the north end", CellIs(tactical, 40, 80, 1, 2));
	board.At(1, 5).Flags = 0;

	DSurface::ViewBounds = savedView;
}

void TestGetObjectAt()
{
	Board board;
	static TacticalClass tactical;
	SetMatrix(tactical);
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct(0, 0, 800, 600);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static HouseClass player;
	player.ArrayIndex = 2;
	HouseClass::CurrentPlayer = &player;
	tactical.TacticalPos = Point2D{1000, 2000};
	TacticalSelectableStruct saved[6];
	for (int i = 0; i < 6; ++i) {
		saved[i] = TacticalClass::TacticalSelectables[i];
	}

	FakeTechno farOne;
	FakeTechno nearOne;
	FakeTechno hidden;
	for (FakeTechno * techno : {&farOne, &nearOne, &hidden}) {
		techno->InLimbo = false;
		techno->IsAlive = true;
	}
	FakeObject plain(AbstractType::Terrain);
	FakeObject vein(AbstractType::Terrain);
	static TerrainTypeClass plainType;
	static TerrainTypeClass veinType;
	veinType.IsVeinhole = true;
	plain.TypePtr = &plainType;
	vein.TypePtr = &veinType;
	FakeObject onCell(AbstractType::Terrain);

	// The pointer at view (103, 110) is map pixel (1103, 2110).
	Point2D const pointer{103, 110};
	auto const place = [](int slot, ObjectClass * object, int x, int y) {
		TacticalClass::TacticalSelectables[slot].Object = object;
		TacticalClass::TacticalSelectables[slot].X = x;
		TacticalClass::TacticalSelectables[slot].Y = y;
	};
	// far: 3 left, 10 up: 9 + 100 / 2 = 59. near: 1 right, 6 up: 1 + 18 =
	// 19. hidden: on the spot (0).
	place(0, &farOne, 1100, 2100);
	place(1, nullptr, 1103, 2110);
	place(2, &nearOne, 1104, 2104);
	place(3, &hidden, 1103, 2110);
	place(4, &plain, 1103, 2110);
	tactical.SelectableCount = 5;

	hidden.InLimbo = true;
	Check("object: the nearest techno; limbo and plain objects do not count",
		tactical.GetObjectAt(&pointer) == &nearOne);
	hidden.InLimbo = false;
	hidden.IsAlive = false;
	Check("object: a dead techno does not count", tactical.GetObjectAt(&pointer) == &nearOne);
	hidden.IsAlive = true;
	Check("object: now the one on the spot", tactical.GetObjectAt(&pointer) == &hidden);
	// Cloaked and not the player's: only on a cell the player senses. Its
	// cell is (0, 0) (location (0, 0, 0)).
	hidden.CloakState = 2;
	hidden.IsOwnedByCurrentPlayer = false;
	Check("object: cloaked and unsensed", tactical.GetObjectAt(&pointer) == &nearOne);
	board.At(0, 0).SensorsOfHouses[2] = 1;
	Check("object: cloaked on a sensed cell", tactical.GetObjectAt(&pointer) == &hidden);
	board.At(0, 0).SensorsOfHouses[2] = 0;
	hidden.IsOwnedByCurrentPlayer = true;
	Check("object: the player's own cloaked techno", tactical.GetObjectAt(&pointer) == &hidden);
	hidden.CloakState = 1;
	hidden.IsOwnedByCurrentPlayer = false;
	Check("object: cloaking is not cloaked", tactical.GetObjectAt(&pointer) == &hidden);
	hidden.CloakState = 0;

	// A veinhole counts although it is no techno.
	place(3, &vein, 1103, 2110);
	Check("object: a veinhole", tactical.GetObjectAt(&pointer) == &vein);
	// Equally near: the earlier entry stays.
	place(4, &hidden, 1103, 2110);
	Check("object: the first of two on the spot", tactical.GetObjectAt(&pointer) == &vein);

	// The limit: 14 across is 196, counted; 10 across and 14 down is
	// 100 + 98 = 198, counted; 10 across and 15 down is 100 + 112.5 = 212
	// (truncated), not.
	tactical.SelectableCount = 1;
	place(0, &farOne, 1103 + 14, 2110);
	Check("object: 196 away", tactical.GetObjectAt(&pointer) == &farOne);
	place(0, &farOne, 1103 + 10, 2110 - 14);
	Check("object: 198 away", tactical.GetObjectAt(&pointer) == &farOne);
	// Nothing near enough: the first object of the cell under the pointer.
	// View (103, 110) plus the camera is lepton (8824, 16880): cell
	// (34, 65).
	place(0, &farOne, 1103 + 10, 2110 - 15);
	Check("object: too far, an empty cell", tactical.GetObjectAt(&pointer) == nullptr);
	board.At(34, 65).FirstObject = &onCell;
	Check("object: too far, the cell's object", tactical.GetObjectAt(&pointer) == &onCell);
	tactical.SelectableCount = 0;
	Check("object: no entries, the cell's object", tactical.GetObjectAt(&pointer) == &onCell);
	board.At(34, 65).FirstObject = nullptr;

	for (int i = 0; i < 6; ++i) {
		TacticalClass::TacticalSelectables[i] = saved[i];
	}
	HouseClass::CurrentPlayer = savedPlayer;
	DSurface::ViewBounds = savedView;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the static terrain types die announcing themselves to the rules (0x71E360)
	TestDestructor();
	TestKilled();
	TestCoordsToCell();
	TestGetObjectAt();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
