// VERIFIES 0x6DA7D0 (TacticalClass::RegisterCellAsVisible)
// VERIFIES 0x4D2790 (FoggedObjectClass::GetFoundationData, named by behavior)
// VERIFIES 0x4D27D0 (FoggedObjectClass::GetClassID)
// VERIFIES 0x4D27B0 (FoggedObjectClass::WhatAmI)
// VERIFIES 0x4D27C0 (FoggedObjectClass::Size)
// VERIFIES 0x486C50 (CellClass::ClearFoggedObjects)
// VERIFIES 0x486BF0 (CellClass::CleanFog)
// VERIFIES 0x4A9CA0 (DisplayClass::RevealFogShroud)
// VERIFIES 0x4A9DD0 (DisplayClass::MapCellFoggedness)
// VERIFIES 0x653830 (RadarClass::RevealFogShroud)
// VERIFIES 0x5678E0 (MapClass::RevealArea2)
// VERIFIES 0x561910 (the initializer of Unsorted::CellSpreadTable)
// VERIFIES 0x561900 (that initializer's entry in the start-up list)
// VERIFIES 0x5638D0 (the initializer of Unsorted::CellSpreadInwardStep)
// VERIFIES 0x5638C0 (that initializer's entry in the start-up list)
// The shroud and fog chain: the cell-spread tables, the cell's fogged
// objects, the two reveal functions of the map object and the area reveal
// on top. Expected values are worked out by hand from the pseudocode and
// the disassembly, except the two table checksums, which come from a small
// Python model (FNV-1a over the stores parsed from the initializers'
// pseudocode, each 16-bit value low byte first, X before Y).
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

unsigned const kCenter = static_cast<unsigned>(CellFlag::CenterRevealed); // 0x1
unsigned const kEdge = static_cast<unsigned>(CellFlag::EdgeRevealed);     // 0x2
unsigned const kToShroud = static_cast<unsigned>(CellFlag::FlagToShroud); // 0x20
unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);           // 0x40
unsigned const kFogged = static_cast<unsigned>(CellFlag::Fogged);         // 0x400000
unsigned const kMapped = static_cast<unsigned>(AltCellFlag::Mapped);      // 0x8
unsigned const kNoFog = static_cast<unsigned>(AltCellFlag::NoFog);        // 0x10

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with cells only where the test asks for them; the map
// redraws (RedrawBitfield 0), so RegisterCellAsVisible works, and the view
// shows everything the tests use.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(2048)
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		MapClass::InvalidCell = CellClass{};
		ZeroCellStart(MapClass::InvalidCell); // the expectations are from zeroed cells
		SavedView = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		world.Tactical.TacticalPos = Point2D{-10000, 0};
		world.Tactical.VisibleCellCount = 0;
		world.Tactical.Redrawing = false;
		world.Scenario.SpecialFlags = 0;
		++Unsorted::CurrentFrame; // a frame no cell has been looked at in
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::Instance.RedrawBitfield = SavedRedraw;
		MapClass::Instance.MapRect = SavedRect;
		MapClass::InvalidCell = CellClass{};
		DSurface::ViewBounds = SavedView;
		TheWorld().Tactical.VisibleCellCount = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			ZeroCellStart(*slot); // the expectations are from zeroed cells
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			slot->IsoTileTypeIndex = 0xFFFF;
		}
		return *slot;
	}
	bool Has(int x, int y) const { return Cells[static_cast<std::size_t>(y * 0x200 + x)] != nullptr; }

	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

bool Registered(CellClass const * cell)
{
	TacticalClass const & tactical = TheWorld().Tactical;
	for (int i = 0; i < tactical.VisibleCellCount; ++i) {
		if (tactical.VisibleCells[i] == cell) {
			return true;
		}
	}
	return false;
}

unsigned Fnv(CellStruct const * table, int count)
{
	unsigned hash = 0x811C9DC5u;
	for (int i = 0; i < count; ++i) {
		short const values[2] = {table[i].X, table[i].Y};
		for (short value : values) {
			unsigned const word = static_cast<unsigned short>(value);
			hash = (hash ^ (word & 0xFF)) * 0x01000193u;
			hash = (hash ^ (word >> 8)) * 0x01000193u;
		}
	}
	return hash;
}

int CountOf(CellStruct const * table, int from, int to, int x, int y)
{
	int count = 0;
	for (int i = from; i < to; ++i) {
		if (table[i].X == x && table[i].Y == y) {
			++count;
		}
	}
	return count;
}

void TestTables()
{
	int const cells[12] = {1, 9, 21, 37, 61, 89, 121, 161, 205, 253, 309, 369};
	for (int i = 0; i < 12; ++i) {
		CheckIs("NumCells", CellSpread::NumCells[i], cells[i]);
	}

	// 0x561910 through 0x561900: the offsets.
	CellStruct const * const table = Unsorted::CellSpreadTable;
	CellStruct const first[9] = {{0, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
	for (int i = 0; i < 9; ++i) {
		Check("spread: the first ring", table[i].X == first[i].X && table[i].Y == first[i].Y);
	}
	CheckIs("spread: checksum (Python model)", Fnv(table, 369), 0x823D9A05u);
	// Rings 0 to 3 are the cells with x*x + y*y <= r*r + r, each once.
	for (int r = 0; r <= 3; ++r) {
		bool exact = true;
		for (int y = -4; y <= 4; ++y) {
			for (int x = -4; x <= 4; ++x) {
				int const want = x * x + y * y <= r * r + r ? 1 : 0;
				exact = exact && CountOf(table, 0, CellSpread::NumCells[r], x, y) == want;
			}
		}
		Check("spread: a small ring is a disc", exact);
	}
	// Up to spread 10 every cell has its opposite and none is listed twice.
	bool symmetric = true;
	for (int i = 0; i < 309; ++i) {
		symmetric = symmetric && CountOf(table, 0, 309, -table[i].X, -table[i].Y) == 1
			&& CountOf(table, 0, 309, table[i].X, table[i].Y) == 1;
	}
	Check("spread: rings 0 to 10 are symmetric", symmetric);
	// Each ring holds only cells its spread reaches, and (r, 0) is in ring r.
	for (int r = 1; r <= 11; ++r) {
		bool inside = true;
		for (int i = CellSpread::NumCells[r - 1]; i < CellSpread::NumCells[r]; ++i) {
			inside = inside && table[i].X >= -r && table[i].X <= r && table[i].Y >= -r && table[i].Y <= r;
		}
		Check("spread: ring within its square", inside);
		CheckIs("spread: (r, 0) is in ring r", CountOf(table, CellSpread::NumCells[r - 1], CellSpread::NumCells[r], r, 0), 1);
	}
	// The quirk of the last ring: (-3, 11) twice (entries 319 and 322),
	// (3, -11) never.
	Check("spread: entry 319", table[319].X == -3 && table[319].Y == 11);
	Check("spread: entry 322 repeats it", table[322].X == -3 && table[322].Y == 11);
	CheckIs("spread: (-3, 11) twice", CountOf(table, 0, 369, -3, 11), 2);
	CheckIs("spread: (3, -11) missing", CountOf(table, 0, 369, 3, -11), 0);
	CheckIs("spread: (3, 11) once", CountOf(table, 0, 369, 3, 11), 1);

	// 0x5638D0 through 0x5638C0: the steps toward the centre.
	CellStruct const * const steps = Unsorted::CellSpreadInwardStep;
	CellStruct const firstSteps[9] = {{0, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {-1, 0}, {1, -1}, {0, -1}, {-1, -1}};
	for (int i = 0; i < 9; ++i) {
		Check("steps: the first ring", steps[i].X == firstSteps[i].X && steps[i].Y == firstSteps[i].Y);
	}
	CheckIs("steps: checksum (Python model)", Fnv(steps, 309), 0xAE5D29BEu);
	// Every step but one leads no further from the centre in either
	// direction; entry 101, for (5, -2), steps outward: (1, 0).
	int outward = 0;
	for (int i = 0; i < 309; ++i) {
		int const x = table[i].X;
		int const y = table[i].Y;
		bool const small = steps[i].X >= -1 && steps[i].X <= 1 && steps[i].Y >= -1 && steps[i].Y <= 1;
		Check("steps: one cell at most", small);
		if (x * steps[i].X > 0 || y * steps[i].Y > 0) {
			++outward;
			CheckIs("steps: the outward one", i, 101);
		}
	}
	CheckIs("steps: one outward step", outward, 1);
	Check("steps: entry 101 belongs to (5, -2)", table[101].X == 5 && table[101].Y == -2);
	Check("steps: entry 101", steps[101].X == 1 && steps[101].Y == 0);
	Check("steps: entry 100, its mirror", table[100].X == -5 && table[100].Y == -2 && steps[100].X == 1 && steps[100].Y == 0);
	Check("steps: the last entry", table[308].X == 1 && table[308].Y == 10 && steps[308].X == 0 && steps[308].Y == -1);
}

void TestRegister()
{
	Board board;
	TacticalClass & tactical = TheWorld().Tactical;
	// Cell (10, 10): centre (2688, 2688); column (2688 * 60 / 2 - 2688 *
	// 60 / 2) / 256 = 0, row (2688 * 30 / 2 * 2) / 256 = 315.
	CellClass & cell = board.At(10, 10);
	cell.AltFlags = kMapped;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 480};
	tactical.TacticalPos = Point2D{0, 300};

	MapClass::Instance.RedrawBitfield = 2;
	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: nothing while the map does not redraw", tactical.VisibleCellCount, 0);
	Check("register: the frame is not noted either", cell.VisibleFrame != Unsorted::CurrentFrame);
	MapClass::Instance.RedrawBitfield = 0;

	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: listed", tactical.VisibleCellCount, 1);
	Check("register: the cell", tactical.VisibleCells[0] == &cell);
	Check("register: redraw asked", tactical.Redrawing);
	CheckIs("register: frame noted", cell.VisibleFrame, Unsorted::CurrentFrame);
	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: once per frame", tactical.VisibleCellCount, 1);
	++Unsorted::CurrentFrame;
	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: again the next frame", tactical.VisibleCellCount, 2);

	// Not mapped: only with VisibilityChanged, which is cleared.
	CellClass & hidden = board.At(11, 10);
	hidden.VisibleFrame = Unsorted::CurrentFrame - 1;
	tactical.RegisterCellAsVisible(&hidden);
	CheckIs("register: an unmapped cell is ignored", tactical.VisibleCellCount, 2);
	CheckIs("register: its frame stays", hidden.VisibleFrame, Unsorted::CurrentFrame - 1);
	hidden.VisibilityChanged = true;
	tactical.RegisterCellAsVisible(&hidden);
	CheckIs("register: unmapped but changed", tactical.VisibleCellCount, 3);
	Check("register: the change is taken", !hidden.VisibilityChanged);

	// The view: 30 pixels left and above, width + 30 right, height + 15
	// below. Row 315 - TacticalPos.Y against -30 and 495.
	struct Case { int posX; int posY; bool listed; };
	Case const cases[] = {
		{0, 345, true},    // row -30
		{0, 346, false},   // row -31
		{0, -180, true},   // row 495
		{0, -181, false},  // row 496
		{30, 300, true},   // column -30
		{31, 300, false},  // column -31
		{-670, 300, true}, // column 670
		{-671, 300, false},
	};
	for (Case const & c : cases) {
		++Unsorted::CurrentFrame;
		tactical.VisibleCellCount = 0;
		tactical.Redrawing = false;
		cell.VisibilityChanged = true;
		tactical.TacticalPos = Point2D{c.posX, c.posY};
		tactical.RegisterCellAsVisible(&cell);
		CheckIs("register: view edge", tactical.VisibleCellCount, c.listed ? 1 : 0);
		// Out of view the frame is noted all the same; the flag and the
		// redraw request are not touched.
		CheckIs("register: frame noted at the edge", cell.VisibleFrame, Unsorted::CurrentFrame);
		Check("register: flag at the edge", cell.VisibilityChanged == !c.listed);
		Check("register: redraw at the edge", tactical.Redrawing == c.listed);
	}

	// The list takes 799 cells; the cell is handled all the same.
	tactical.TacticalPos = Point2D{0, 300};
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 798;
	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: entry 798", tactical.VisibleCellCount, 799);
	Check("register: stored there", tactical.VisibleCells[798] == &cell);
	++Unsorted::CurrentFrame;
	tactical.VisibleCells[799] = nullptr;
	tactical.Redrawing = false;
	cell.VisibilityChanged = true;
	tactical.RegisterCellAsVisible(&cell);
	CheckIs("register: full at 799", tactical.VisibleCellCount, 799);
	Check("register: the last entry is never written", tactical.VisibleCells[799] == nullptr);
	Check("register: full, flag cleared all the same", !cell.VisibilityChanged && tactical.Redrawing);
	tactical.VisibleCellCount = 0;
}

int destroyed = 0;

struct WatchedFog : FoggedObjectClass
{
	~WatchedFog() override { ++destroyed; }
};

DynamicVectorClass<FoggedObjectClass *> * List(std::initializer_list<FoggedObjectClass *> items)
{
	auto * const list = new DynamicVectorClass<FoggedObjectClass *>;
	for (FoggedObjectClass * item : items) {
		list->AddItem(item);
	}
	return list;
}

void TestFoggedObject()
{
	FoggedObjectClass fogged;
	CheckIs("fogged: kind", static_cast<int>(fogged.WhatAmI()), 0x3D);
	CheckIs("fogged: size", fogged.Size(), 0x78);
	ClassID id{};
	ClassID const want{0x1C470B0Eu, 0x69D7, 0x11D2, {0xB8, 0xF2, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	Check("fogged: class id", fogged.GetClassID(&id) == 0 && std::memcmp(&id, &want, sizeof id) == 0);
	Check("fogged: class id without a pointer", fogged.GetClassID(nullptr) == static_cast<long>(0x80004003u));

	static BuildingTypeClass type;
	static CellStruct foundation[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	type.FoundationData = foundation;
	FoggedObjectClass::DrawRecord record;
	record.Type = &type;
	fogged.DrawRecords.AddItem(record);
	Check("fogged: no foundation for a kind that is not a building", fogged.GetFoundationData() == nullptr);
	fogged.CoveredType = AbstractType::Terrain;
	Check("fogged: nor for terrain", fogged.GetFoundationData() == nullptr);
	fogged.CoveredType = AbstractType::Building;
	Check("fogged: a building's is its first picture's type's", fogged.GetFoundationData() == foundation);
	FoggedObjectClass bare;
	bare.CoveredType = AbstractType::Building;
	Check("fogged: a building without a picture has none", bare.GetFoundationData() == nullptr);
	type.FoundationData = nullptr;
	// The destructor (0x4D1650) of a fogged building looks its cell up on
	// the map, and there is none here: both leave as plain objects.
	fogged.CoveredType = AbstractType::None;
	bare.CoveredType = AbstractType::None;
}

void TestClearFoggedObjects()
{
	Board board;
	static BuildingTypeClass type;
	static CellStruct foundation[4] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationData = foundation;

	CellClass & home = board.At(10, 10);
	CellClass & east = board.At(11, 10);
	CellClass & south = board.At(10, 11);
	CellClass & far = board.At(30, 30);

	// A fogged building on three cells, listed on each; a fogged tree on
	// the first cell only; another one elsewhere.
	auto * const building = new WatchedFog;
	building->CoveredType = AbstractType::Building;
	building->Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	FoggedObjectClass::DrawRecord record;
	record.Type = &type;
	building->DrawRecords.AddItem(record);
	auto * const tree = new WatchedFog;
	tree->CoveredType = AbstractType::Terrain;
	auto * const eastTree = new WatchedFog;
	auto * const other = new WatchedFog;

	home.FoggedObjects = List({tree, building});
	east.FoggedObjects = List({eastTree, building});
	// The third cell has no list: nothing to take the building out of.
	south.FoggedObjects = nullptr;
	far.FoggedObjects = List({other});
	DynamicVectorClass<FoggedObjectClass *> * const eastList = east.FoggedObjects;

	destroyed = 0;
	south.ClearFoggedObjects();
	CheckIs("clear: a cell without a list", destroyed, 0);

	home.ClearFoggedObjects();
	CheckIs("clear: both objects of the cell destroyed", destroyed, 2);
	Check("clear: the cell's list is gone", home.FoggedObjects == nullptr);
	Check("clear: the neighbour keeps its list", east.FoggedObjects == eastList);
	CheckIs("clear: the building is off the neighbour's list", eastList->Count, 1);
	Check("clear: the neighbour's own object stays", eastList->Items[0] == eastTree);
	CheckIs("clear: a list elsewhere is untouched", far.FoggedObjects->Count, 1);

	east.ClearFoggedObjects();
	far.ClearFoggedObjects();
	CheckIs("clear: the rest", destroyed, 4);
	Check("clear: all lists gone", east.FoggedObjects == nullptr && far.FoggedObjects == nullptr);
	type.FoundationData = nullptr;
}

void TestCleanFog()
{
	Board board;
	// Step k looks at (20 + k, 20 + k) and counts with Level 2k - 1 to
	// 2k + 1.
	CellClass & first = board.At(20, 20);   // k 0, Level 0: counts
	CellClass & second = board.At(21, 21);  // k 1, Level 2: counts
	CellClass & third = board.At(22, 22);   // k 2, Level 0: too low
	CellClass & fourth = board.At(23, 23);  // k 3, Level 7: counts
	CellClass & fifth = board.At(24, 24);   // k 4, Level 10: too high
	CellClass & seventh = board.At(26, 26); // k 6, Level 11: counts
	CellClass & eighth = board.At(27, 27);  // never looked at
	second.Level = 2;
	fourth.Level = 7;
	fifth.Level = 10;
	seventh.Level = 11;
	eighth.Level = 13;
	CellClass * const all[] = {&first, &second, &third, &fourth, &fifth, &seventh, &eighth};
	destroyed = 0;
	for (CellClass * cell : all) {
		cell->Flags = kFogged | kEdge;
		cell->FoggedObjects = List({new WatchedFog});
	}
	first.CleanFog();
	bool const cleaned[] = {true, true, false, true, false, true, false};
	for (int i = 0; i < 7; ++i) {
		Check("clean fog: the fogged mark", (all[i]->Flags == kEdge) == cleaned[i]);
		Check("clean fog: the fogged objects", (all[i]->FoggedObjects == nullptr) == cleaned[i]);
	}
	CheckIs("clean fog: four objects destroyed", destroyed, 4);
	for (CellClass * cell : all) {
		cell->ClearFoggedObjects();
	}
}

void TestRevealFogShroud()
{
	Board board;
	World & world = TheWorld();
	TacticalClass & tactical = world.Tactical;
	static HouseClass house;

	// A lone cell, never seen; every neighbour is off the board (the
	// invalid cell, neither mapped nor uncovered).
	CellClass & lone = board.At(30, 30);
	lone.Flags = kPlot | kFogged;
	CellStruct at{30, 30};
	Check("shroud: a hidden cell changes", DisplayClass::Instance.RevealFogShroud(&at, &house, false));
	// Reduce: the counter 0 goes to -1 and the cell, not clear before,
	// becomes Mapped and NoFog. With all eight neighbours hidden both
	// pictures are -2. No fog of war in the scenario: the Fogged mark stays.
	CheckIs("shroud: flags", lone.Flags, kEdge | kFogged);
	CheckIs("shroud: other flags", lone.AltFlags, kMapped | kNoFog);
	CheckIs("shroud: counter", lone.ShroudCounter, -1);
	CheckIs("shroud: picture", lone.Visibility, -2);
	CheckIs("shroud: fog picture", lone.Foggedness, -2);
	Check("shroud: registered for drawing", Registered(&lone));
	CheckIs("shroud: one cell registered", tactical.VisibleCellCount, 1);

	// Again: nothing changes any more (the counter still drops).
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("shroud: the second call changes nothing", !DisplayClass::Instance.RevealFogShroud(&at, &house, false));
	CheckIs("shroud: counter drops again", lone.ShroudCounter, -2);
	CheckIs("shroud: flags kept", lone.Flags, kEdge | kFogged);
	CheckIs("shroud: nothing registered", tactical.VisibleCellCount, 0);

	// With the fog of war on, a cell uncovered for the first time loses
	// its fogged mark and objects (CleanFog); one uncovered before does not.
	world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	CellClass & foggy = board.At(34, 30);
	foggy.Flags = kFogged;
	destroyed = 0;
	foggy.FoggedObjects = List({new WatchedFog});
	CellStruct foggyAt{34, 30};
	Check("shroud: first sight under fog of war", DisplayClass::Instance.RevealFogShroud(&foggyAt, &house, false));
	CheckIs("shroud: the fogged mark is cleaned", foggy.Flags, kEdge);
	Check("shroud: the fogged objects too", foggy.FoggedObjects == nullptr && destroyed == 1);
	CellClass & seen = board.At(38, 30);
	seen.Flags = kFogged | kEdge;
	seen.FoggedObjects = List({new WatchedFog});
	CellStruct seenAt{38, 30};
	DisplayClass::Instance.RevealFogShroud(&seenAt, &house, false);
	CheckIs("shroud: a cell uncovered before keeps the mark", seen.Flags, kEdge | kFogged);
	Check("shroud: and its objects", seen.FoggedObjects != nullptr && destroyed == 1);
	seen.ClearFoggedObjects();
	world.Scenario.SpecialFlags = 0;

	// A cell in the middle of mapped, uncovered ground, with `increase`:
	// the counter rises to 1 (ceiling 2), which marks the cell to be
	// shrouded; both pictures become -1, so NoFog and CenterRevealed are
	// set. It was mapped and uncovered, yet the pictures changed.
	for (int y = 49; y <= 51; ++y) {
		for (int x = 49; x <= 51; ++x) {
			CellClass & cell = board.At(x, y);
			cell.AltFlags = kMapped;
			cell.Flags = kEdge;
		}
	}
	CellClass & middle = board.At(50, 50);
	middle.Flags = kEdge | kPlot;
	middle.GapsCoveringThisCell = 2;
	CellStruct middleAt{50, 50};
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("shroud: pictures change", DisplayClass::Instance.RevealFogShroud(&middleAt, &house, true));
	CheckIs("shroud: middle flags", middle.Flags, kEdge | kToShroud | kCenter);
	CheckIs("shroud: middle other flags", middle.AltFlags, kMapped | kNoFog);
	CheckIs("shroud: middle counter", middle.ShroudCounter, 1);
	CheckIs("shroud: middle picture", middle.Visibility, -1);
	CheckIs("shroud: middle fog picture", middle.Foggedness, -1);
	Check("shroud: middle registered", Registered(&middle));
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("shroud: middle, second call", !DisplayClass::Instance.RevealFogShroud(&middleAt, &house, true));
	CheckIs("shroud: middle counter rises", middle.ShroudCounter, 2);
	CheckIs("shroud: middle, nothing registered", tactical.VisibleCellCount, 0);

	// One hidden neighbour to the east (+1, 0): picture 2 for the shroud
	// (the neighbour is not mapped) and for the fog (it is not uncovered).
	CellClass & edge = board.At(50, 49);
	board.At(51, 49).AltFlags = 0;
	board.At(51, 49).Flags = 0;
	// (50, 49) has the board's edge to the north: (49..51, 48) are missing.
	// Hidden: (-1, -1) 0x40, (0, -1) 0x80, (1, -1) 0x01 and (1, 0) 0x02:
	// entry 0xC3 of the picture table is 3.
	CellStruct edgeAt{50, 49};
	Check("shroud: an edge cell changes", DisplayClass::Instance.RevealFogShroud(&edgeAt, &house, false));
	CheckIs("shroud: edge picture", edge.Visibility, 3);
	CheckIs("shroud: edge fog picture", edge.Foggedness, 3);
	CheckIs("shroud: an edge picture sets no CenterRevealed", edge.Flags, kEdge);
	// The counter fell to -1 and the cell, mapped but not fog-free, was
	// cleared by that: NoFog comes from the counter, not from the picture.
	CheckIs("shroud: edge other flags", edge.AltFlags, kMapped | kNoFog);
}

void TestRadarForward()
{
	Board board;
	static HouseClass house;
	CellClass & lone = board.At(30, 30);
	CellStruct at{30, 30};
	Check("radar: forwards, changed", RadarClass::Instance.RevealFogShroud(&at, &house, false));
	CheckIs("radar: DisplayClass's body ran", lone.Flags, kEdge);
	CheckIs("radar: with the counter going down", lone.ShroudCounter, -1);
	Check("radar: forwards, unchanged", !RadarClass::Instance.RevealFogShroud(&at, &house, false));
	CellClass & other = board.At(40, 30);
	other.GapsCoveringThisCell = 3;
	CellStruct otherAt{40, 30};
	RadarClass::Instance.RevealFogShroud(&otherAt, &house, true);
	CheckIs("radar: `increase` is handed on", other.ShroudCounter, 1);
}

void TestMapCellFoggedness()
{
	Board board;
	World & world = TheWorld();
	TacticalClass & tactical = world.Tactical;
	static HouseClass house;

	// A lone mapped cell: uncovered, picture -2 (every neighbour fogged).
	CellClass & lone = board.At(40, 40);
	lone.AltFlags = kMapped;
	lone.Flags = kPlot | kFogged;
	lone.Foggedness = 0;
	CellStruct at{40, 40};
	Check("fog: a fogged cell changes", DisplayClass::Instance.MapCellFoggedness(&at, &house));
	CheckIs("fog: flags", lone.Flags, kEdge | kFogged);
	CheckIs("fog: picture", lone.Foggedness, -2);
	CheckIs("fog: the shroud's counter is not touched", lone.ShroudCounter, 0);
	Check("fog: registered", Registered(&lone));
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("fog: the second call changes nothing", !DisplayClass::Instance.MapCellFoggedness(&at, &house));
	CheckIs("fog: nothing registered", tactical.VisibleCellCount, 0);

	// Under the fog of war the first sight cleans the fogged mark.
	world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	CellClass & foggy = board.At(44, 40);
	foggy.Flags = kFogged;
	destroyed = 0;
	foggy.FoggedObjects = List({new WatchedFog});
	CellStruct foggyAt{44, 40};
	DisplayClass::Instance.MapCellFoggedness(&foggyAt, &house);
	CheckIs("fog: the fogged mark is cleaned", foggy.Flags, kEdge);
	Check("fog: the fogged objects too", foggy.FoggedObjects == nullptr && destroyed == 1);
	world.Scenario.SpecialFlags = 0;

	// A 5 x 5 block (60..64), all uncovered but the middle, pictures unset
	// (77). Uncovering the middle: its picture is -1, CenterRevealed. Each
	// of its eight neighbours now has no fogged neighbour left: picture
	// -1, so it gets CenterRevealed and the cells around it get their
	// picture. The outer ring keeps the board's edge: top middle hides
	// 0x40 | 0x80 | 0x01 = 0xC1 (picture 1), left middle 0x40 | 0x20 |
	// 0x10 = 0x70 (8), right middle 0x01 | 0x02 | 0x04 = 0x07 (2), bottom
	// middle 0x10 | 0x08 | 0x04 = 0x1C (4).
	for (int y = 60; y <= 64; ++y) {
		for (int x = 60; x <= 64; ++x) {
			CellClass & cell = board.At(x, y);
			cell.AltFlags = kMapped;
			cell.Flags = kEdge;
			cell.Foggedness = 77;
		}
	}
	CellClass & middle = board.At(62, 62);
	middle.Flags = 0;
	CellStruct middleAt{62, 62};
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("fog: the middle changes", DisplayClass::Instance.MapCellFoggedness(&middleAt, &house));
	CheckIs("fog: middle flags", middle.Flags, kEdge | kCenter);
	CheckIs("fog: middle picture", middle.Foggedness, -1);
	for (int y = 61; y <= 63; ++y) {
		for (int x = 61; x <= 63; ++x) {
			CellClass & cell = board.At(x, y);
			CheckIs("fog: the inner ring is clear", cell.Flags, kEdge | kCenter);
			CheckIs("fog: inner pictures", cell.Foggedness, -1);
			Check("fog: inner cells registered", Registered(&cell));
		}
	}
	CheckIs("fog: top middle", board.At(62, 60).Foggedness, 1);
	CheckIs("fog: left middle", board.At(60, 62).Foggedness, 8);
	CheckIs("fog: right middle", board.At(64, 62).Foggedness, 2);
	CheckIs("fog: bottom middle", board.At(62, 64).Foggedness, 4);
	CheckIs("fog: the outer ring keeps its flags", board.At(62, 60).Flags, kEdge);
	Check("fog: outer cells registered", Registered(&board.At(62, 60)));
	// Every cell of the block is listed once (one registration per frame).
	CheckIs("fog: 25 cells registered", tactical.VisibleCellCount, 25);

	// A neighbour with an edge picture takes the new one: the pair (70,
	// 70), (71, 70), both uncovered already, the second with a stale
	// picture. Its hidden neighbours are all but (-1, 0): 0xFF - 0x20 =
	// 0xDF, picture 7 (row 0xD0 of the table: 24 24 18 18 28 28 18 18 5
	// 5 7 7 5 5 7 7).
	CellClass & left = board.At(70, 70);
	CellClass & right = board.At(71, 70);
	left.Flags = kEdge;
	right.Flags = kEdge;
	left.Foggedness = 13; // all but (+1, 0) hidden: 0xFF - 0x02 = 0xFD, picture 13
	right.Foggedness = 77;
	CellStruct leftAt{70, 70};
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	right.AltFlags = kMapped;
	Check("fog: an uncovered cell with its picture does not change",
		!DisplayClass::Instance.MapCellFoggedness(&leftAt, &house));
	CheckIs("fog: the neighbour's picture is brought up to date", right.Foggedness, 7);
	Check("fog: and the neighbour registered", Registered(&right));
	CheckIs("fog: the neighbour gets no CenterRevealed", right.Flags, kEdge);
	// A fogged neighbour (picture -2) is left alone: the invalid cell's
	// picture is not written.
	CheckIs("fog: fogged neighbours keep their picture", MapClass::InvalidCell.Foggedness, 0);
}

template <class Base>
struct Playable : Base
{
	bool vt_entry_10() override { return false; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool UnfixAlliances() override { return false; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int, DynamicVectorClass<CellStruct> *,
		unsigned char *) override
	{
		return result;
	}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

// A mode that answers slot 1 like the cooperative one.
struct AnsweringMode : Playable<MPBattleClass>
{
	bool vt_entry_04() override { return true; }
};

struct Reveal
{
	Reveal()
	{
		SavedPlayer = HouseClass::CurrentPlayer;
		SavedMode = SessionClass::Instance.GameMode;
		SavedMPMode = SessionClass::Instance.MPGameMode;
		SavedFactor = TacticalClass::HeightToPixelFactor;
		SavedLevelHeight = MapClass::LevelHeight;
		HouseClass::CurrentPlayer = nullptr;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MPGameMode = nullptr;
		TacticalClass::HeightToPixelFactor = 0.25;
		MapClass::LevelHeight = 104;
		TheWorld().Rules.RevealByHeight = false;
		TheWorld().Rules.AllyReveal = false;
	}
	~Reveal()
	{
		HouseClass::CurrentPlayer = SavedPlayer;
		SessionClass::Instance.GameMode = SavedMode;
		SessionClass::Instance.MPGameMode = SavedMPMode;
		TacticalClass::HeightToPixelFactor = SavedFactor;
		MapClass::LevelHeight = SavedLevelHeight;
		TheWorld().Rules.RevealByHeight = false;
		TheWorld().Rules.AllyReveal = false;
	}
	HouseClass * SavedPlayer;
	int SavedMode;
	MPGameModeClass * SavedMPMode;
	double SavedFactor;
	int SavedLevelHeight;
};

// A block of fresh cells, each marked IsPlot (the mark every visited cell
// loses), and the question which of them a reveal uncovered.
void Fill(Board & board, int left, int top, int right, int bottom)
{
	for (int y = top; y <= bottom; ++y) {
		for (int x = left; x <= right; ++x) {
			CellClass & cell = board.At(x, y);
			cell.Flags = kPlot;
			cell.AltFlags = 0;
			cell.ShroudCounter = 0;
		}
	}
}

bool Uncovered(Board & board, int x, int y)
{
	return (board.At(x, y).Flags & kEdge) != 0;
}

int CountUncovered(Board & board, int left, int top, int right, int bottom)
{
	int count = 0;
	for (int y = top; y <= bottom; ++y) {
		for (int x = left; x <= right; ++x) {
			count += Uncovered(board, x, y) ? 1 : 0;
		}
	}
	return count;
}

CoordStruct CellCentre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

void TestRevealArea()
{
	World & world = TheWorld();
	Reveal reveal;
	CoordStruct const centre = CellCentre(100, 100);

	// No house and no player: spread 1 is the 3 x 3 block; the shroud is
	// lifted (RevealFogShroud, counter down, the cell mapped).
	{
		Board board;
		Fill(board, 96, 96, 104, 104);
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, false, false);
		CheckIs("area: spread 1 uncovers nine cells", CountUncovered(board, 96, 96, 104, 104), 9);
		for (int y = 99; y <= 101; ++y) {
			for (int x = 99; x <= 101; ++x) {
				CellClass & cell = board.At(x, y);
				Check("area: the 3 x 3 block", (cell.Flags & kEdge) != 0 && (cell.Flags & kPlot) == 0);
				CheckIs("area: mapped", cell.AltFlags, kMapped | kNoFog);
				CheckIs("area: counter down", cell.ShroudCounter, -1);
			}
		}
		CheckIs("area: a cell outside keeps its mark", board.At(102, 100).Flags, kPlot);
	}
	// `increase` reaches RevealFogShroud.
	{
		Board board;
		Fill(board, 99, 99, 101, 101);
		board.At(101, 100).GapsCoveringThisCell = 5;
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, false, true);
		CheckIs("area: counter up", board.At(101, 100).ShroudCounter, 1);
	}
	// Spread 2: the 21 cells with x*x + y*y <= 6 (the distance is cut to
	// whole cells: sqrt(5) counts as 2). Spread 0: nothing.
	{
		Board board;
		Fill(board, 96, 96, 104, 104);
		MapClass::Instance.RevealArea2(&centre, 0, nullptr, false, false, false, false, false);
		CheckIs("area: spread 0 does nothing", CountUncovered(board, 96, 96, 104, 104), 0);
		CheckIs("area: not even the plot mark", board.At(100, 100).Flags, kPlot);
		MapClass::Instance.RevealArea2(&centre, 2, nullptr, false, false, false, false, false);
		CheckIs("area: spread 2 uncovers 21 cells", CountUncovered(board, 96, 96, 104, 104), 21);
		Check("area: (2, 1) is in", Uncovered(board, 102, 101));
		Check("area: (2, 2) is not", !Uncovered(board, 102, 102));
	}
	// A spread above 10 is 10.
	{
		Board board;
		Fill(board, 88, 100, 112, 100);
		MapClass::Instance.RevealArea2(&centre, 25, nullptr, false, false, false, false, false);
		CheckIs("area: a row of 21 at spread 10", CountUncovered(board, 88, 100, 112, 100), 21);
		Check("area: 10 cells east", Uncovered(board, 110, 100));
		Check("area: not 11", !Uncovered(board, 111, 100));
	}
	// The outer rings only: with spread 3 all but the first entry (the
	// centre), with spread 4 all but the first nine; not when [General]
	// RevealByHeight is on, and not for a spread of 2.
	{
		Board board;
		Fill(board, 95, 95, 105, 105);
		MapClass::Instance.RevealArea2(&centre, 3, nullptr, true, false, false, false, false);
		CheckIs("area: outer rings of 3: 36 cells", CountUncovered(board, 95, 95, 105, 105), 36);
		Check("area: outer rings of 3: not the centre", !Uncovered(board, 100, 100));
		CheckIs("area: outer rings: the centre keeps its mark", board.At(100, 100).Flags, kPlot);
		Check("area: outer rings of 3: its neighbour", Uncovered(board, 101, 100));
	}
	{
		Board board;
		Fill(board, 95, 95, 105, 105);
		MapClass::Instance.RevealArea2(&centre, 4, nullptr, true, false, false, false, false);
		CheckIs("area: outer rings of 4: 52 cells", CountUncovered(board, 95, 95, 105, 105), 52);
		CheckIs("area: outer rings of 4: none of the 3 x 3", CountUncovered(board, 99, 99, 101, 101), 0);
		Check("area: outer rings of 4: two cells east", Uncovered(board, 102, 100));
	}
	{
		Board board;
		Fill(board, 95, 95, 105, 105);
		MapClass::Instance.RevealArea2(&centre, 2, nullptr, true, false, false, false, false);
		CheckIs("area: outer rings of 2 is everything", CountUncovered(board, 95, 95, 105, 105), 21);
	}
	{
		Board board;
		Fill(board, 95, 95, 105, 105);
		world.Rules.RevealByHeight = true;
		MapClass::Instance.RevealArea2(&centre, 3, nullptr, true, false, false, false, false);
		world.Rules.RevealByHeight = false;
		CheckIs("area: outer rings with RevealByHeight is everything", CountUncovered(board, 95, 95, 105, 105), 37);
	}
	// The centre must be on the map: Width 100 wants x + y above 100.
	{
		Board board;
		Fill(board, 48, 48, 52, 52);
		CoordStruct const outside = CellCentre(50, 50);
		MapClass::Instance.RevealArea2(&outside, 1, nullptr, false, false, false, false, false);
		CheckIs("area: a centre off the map", CountUncovered(board, 48, 48, 52, 52), 0);
		// Centre (50, 51) is on it; cells with x + y <= 100 are not.
		CoordStruct const inside = CellCentre(50, 51);
		MapClass::Instance.RevealArea2(&inside, 1, nullptr, false, false, false, false, false);
		CheckIs("area: only the cells on the map", CountUncovered(board, 48, 48, 52, 52), 6);
		Check("area: (49, 51) is off the map", !Uncovered(board, 49, 51));
		Check("area: (50, 51) is on it", Uncovered(board, 50, 51));
	}
	// Height moves the centre: a rise of 30 pixels (120 leptons with the
	// factor 0.25) is one cell up the map in both directions.
	{
		Board board;
		Fill(board, 96, 96, 104, 104);
		CoordStruct const raised = CellCentre(100, 100, 120);
		MapClass::Instance.RevealArea2(&raised, 1, nullptr, false, false, false, false, false);
		CheckIs("area: raised, nine cells", CountUncovered(board, 96, 96, 104, 104), 9);
		Check("area: raised, the block moved", Uncovered(board, 98, 98) && !Uncovered(board, 101, 101));
		// 116 leptons are 29 pixels: no move yet.
		Fill(board, 96, 96, 104, 104);
		CoordStruct const lower = CellCentre(100, 100, 116);
		MapClass::Instance.RevealArea2(&lower, 1, nullptr, false, false, false, false, false);
		Check("area: 29 pixels do not move it", Uncovered(board, 101, 101) && !Uncovered(board, 98, 98));
	}
	// The height check ([General] RevealByHeight and the parameter): the
	// cell one step toward the centre, moved two cells down the map (the
	// centre itself was not moved here), must not lie more than three
	// levels above the revealer. For spread 1 that is (102, 102) for all
	// nine cells.
	{
		Board board;
		Fill(board, 96, 96, 104, 104);
		board.At(102, 102).Level = 4;
		world.Rules.RevealByHeight = true;
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, true, false);
		CheckIs("area: a wall four levels up hides everything", CountUncovered(board, 96, 96, 104, 104), 0);
		CheckIs("area: hidden cells keep their plot mark", board.At(100, 100).Flags, kPlot);
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, false, false);
		CheckIs("area: not without the parameter", CountUncovered(board, 96, 96, 104, 104), 9);
		Fill(board, 96, 96, 104, 104);
		world.Rules.RevealByHeight = false;
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, true, false);
		CheckIs("area: not without the rule", CountUncovered(board, 96, 96, 104, 104), 9);
		Fill(board, 96, 96, 104, 104);
		world.Rules.RevealByHeight = true;
		board.At(102, 102).Level = 3;
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, false, true, false);
		CheckIs("area: three levels up is seen over", CountUncovered(board, 96, 96, 104, 104), 9);
		// A revealer one level up (104 leptons, 26 pixels: no move) sees
		// over four.
		Fill(board, 96, 96, 104, 104);
		board.At(102, 102).Level = 4;
		CoordStruct const higher = CellCentre(100, 100, 104);
		MapClass::Instance.RevealArea2(&higher, 1, nullptr, false, false, false, true, false);
		CheckIs("area: from one level up", CountUncovered(board, 96, 96, 104, 104), 9);
		// The parameter YRpp calls RevealByHeight is not read.
		Fill(board, 96, 96, 104, 104);
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, true, false, false, false);
		CheckIs("area: the fifth parameter does nothing", CountUncovered(board, 96, 96, 104, 104), 9);
		world.Rules.RevealByHeight = false;
	}
	// Fog only: MapCellFoggedness for mapped cells still fogged somewhere;
	// the shroud's counter is not touched. Unmapped cells and cells with
	// both fog bits only lose the plot mark.
	{
		Board board;
		Fill(board, 99, 99, 101, 101);
		for (int y = 99; y <= 101; ++y) {
			for (int x = 99; x <= 101; ++x) {
				board.At(x, y).AltFlags = kMapped;
			}
		}
		board.At(99, 99).AltFlags = 0;
		board.At(101, 101).Flags = kPlot | kCenter | kEdge;
		board.At(101, 101).Foggedness = 77;
		MapClass::Instance.RevealArea2(&centre, 1, nullptr, false, false, true, false, false);
		CheckIs("area: fog lifted from the mapped cells", CountUncovered(board, 99, 99, 101, 101), 8);
		CheckIs("area: fog only, the counter stays", board.At(100, 100).ShroudCounter, 0);
		CheckIs("area: fog only, not mapped by it", board.At(100, 100).AltFlags, kMapped);
		CheckIs("area: an unmapped cell only loses the mark", board.At(99, 99).Flags, 0);
		CheckIs("area: a clear cell too", board.At(101, 101).Flags, kCenter | kEdge);
		CheckIs("area: a clear cell's picture is not asked", board.At(101, 101).Foggedness, 77);
	}

	// The house.
	static HouseTypeClass playerCountry;
	static HouseTypeClass otherCountry;
	static HouseClass player;
	static HouseClass other;
	playerCountry.ArrayIndex = 3;
	otherCountry.ArrayIndex = 5;
	player.Type = &playerCountry;
	player.ArrayIndex = 0;
	other.Type = &otherCountry;
	other.ArrayIndex = 1;
	struct Case
	{
		char const * what;
		HouseClass * house;
		HouseClass * current;
		unsigned visibleTo;
		unsigned allies;
		bool allyReveal;
		bool reveals;
	};
	Case const cases[] = {
		{"house: the player's own", &player, &player, 0, 0, false, true},
		{"house: another house", &other, &player, 0, 0, false, false},
		{"house: one the player sees through (bit of the player's country, 3)", &other, &player, 1u << 3, 0, false, true},
		{"house: the bit of the player's house index (0) is not it", &other, &player, 1u << 0, 0, false, false},
		{"house: an ally without AllyReveal", &other, &player, 0, 1u << 0, false, false},
		{"house: an ally with AllyReveal", &other, &player, 0, 1u << 0, true, true},
		{"house: AllyReveal without the alliance", &other, &player, 0, 0, true, false},
		{"house: no house, but a player", nullptr, &player, 0, 0, false, false},
		{"house: a house, but no player", &other, nullptr, 1u << 3, 1u << 0, true, false},
	};
	for (Case const & c : cases) {
		Board board;
		Fill(board, 99, 99, 101, 101);
		HouseClass::CurrentPlayer = c.current;
		other.RadarVisibleTo = c.visibleTo;
		other.Allies = c.allies;
		world.Rules.AllyReveal = c.allyReveal;
		MapClass::Instance.RevealArea2(&centre, 1, c.house, false, false, false, false, false);
		CheckIs(c.what, CountUncovered(board, 99, 99, 101, 101), c.reveals ? 9 : 0);
		if (!c.reveals) {
			CheckIs("house: nothing is visited", board.At(100, 100).Flags, kPlot);
		}
	}
	HouseClass::CurrentPlayer = nullptr;
	other.RadarVisibleTo = 0;
	other.Allies = 0;
	world.Rules.AllyReveal = false;

	// The three cells a LAN or internet game never uncovers (Width 100,
	// Height 100): (7, 105), (13, 111), (113, 185); only when the mode
	// does not answer slot 1, and not for the fog.
	static Playable<MPBattleClass> battle;
	static AnsweringMode answering;
	struct Fixed { int x; int y; };
	Fixed const fixed[] = {{7, 105}, {13, 111}, {113, 185}};
	for (Fixed const & f : fixed) {
		CoordStruct const where = CellCentre(f.x, f.y);
		for (int mode : {3, 4}) {
			Board board;
			Fill(board, f.x - 1, f.y - 1, f.x + 1, f.y + 1);
			SessionClass::Instance.GameMode = mode;
			SessionClass::Instance.MPGameMode = &battle;
			MapClass::Instance.RevealArea2(&where, 1, nullptr, false, false, false, false, false);
			Check("online: the fixed cell stays covered", !Uncovered(board, f.x, f.y));
			CheckIs("online: it loses its plot mark all the same", board.At(f.x, f.y).Flags, 0);
			Check("online: the cell beside it is uncovered", Uncovered(board, f.x + 1, f.y) && Uncovered(board, f.x, f.y - 1));
		}
		{
			Board board;
			Fill(board, f.x - 1, f.y - 1, f.x + 1, f.y + 1);
			for (int y = f.y - 1; y <= f.y + 1; ++y) {
				for (int x = f.x - 1; x <= f.x + 1; ++x) {
					board.At(x, y).AltFlags = kMapped;
				}
			}
			SessionClass::Instance.GameMode = 3;
			SessionClass::Instance.MPGameMode = &battle;
			MapClass::Instance.RevealArea2(&where, 1, nullptr, false, false, true, false, false);
			Check("online: the fog is lifted from the fixed cell", Uncovered(board, f.x, f.y));
		}
		struct Offline { int mode; MPGameModeClass * game; };
		Offline const offline[] = {{5, &battle}, {0, &battle}, {3, nullptr}, {3, &answering}, {4, &answering}};
		for (Offline const & o : offline) {
			Board board;
			Fill(board, f.x - 1, f.y - 1, f.x + 1, f.y + 1);
			SessionClass::Instance.GameMode = o.mode;
			SessionClass::Instance.MPGameMode = o.game;
			MapClass::Instance.RevealArea2(&where, 1, nullptr, false, false, false, false, false);
			Check("online: elsewhere the fixed cell is uncovered", Uncovered(board, f.x, f.y));
		}
	}
	// Only the one Y: (7, Width + 4) beside the fixed cell is uncovered.
	{
		Board board;
		Fill(board, 6, 103, 8, 105);
		SessionClass::Instance.GameMode = 3;
		SessionClass::Instance.MPGameMode = &battle;
		CoordStruct const where = CellCentre(7, 104);
		MapClass::Instance.RevealArea2(&where, 1, nullptr, false, false, false, false, false);
		Check("online: (7, Width + 4) is uncovered", Uncovered(board, 7, 104));
		Check("online: (7, Width + 5) is not", !Uncovered(board, 7, 105));
		Check("online: (8, Width + 5) is", Uncovered(board, 8, 105));
	}
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPGameMode = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	TestTables();
	TestRegister();
	TestFoggedObject();
	TestClearFoggedObjects();
	TestCleanFog();
	TestRevealFogShroud();
	TestRadarForward();
	TestMapCellFoggedness();
	TestRevealArea();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
