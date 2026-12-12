// A cell is uncovered (wave 12a).
// VERIFIES 0x4A9890 (DisplayClass::MapCell)
//
// Expected values by hand from the disassembly and the edge pictures of
// TacticalClass::GetOcclusion (0x6D8700, converted; the table at
// 0x7F4194: 0xFF hidden is -2, none hidden -1, the top three hidden (0xC1)
// 1, the left three (0x70) 8, the right three (0x07) 2, the bottom three
// (0x1C) 4, the top-left five (0xF1) 9, top-right (0xC7) 3, bottom-left
// (0x7C) 12, bottom-right (0x1F) 6). The board is the one of
// w8a_fog_test: cells only where the test asks for them, the others the
// invalid cell (never mapped, never uncovered). An unmapped neighbour's
// picture is -2 or -1, so the calls back into MapCell (slot 36) are never
// reached from a single uncovering; they are not exercised.
#include "fakes.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

namespace {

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
	Board() : Cells(0x40000, nullptr), Storage(256)
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		MapClass::InvalidCell = CellClass{};
		ZeroCellStart(MapClass::InvalidCell);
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
			ZeroCellStart(*slot);
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			slot->IsoTileTypeIndex = 0xFFFF;
		}
		return *slot;
	}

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

void TestLone()
{
	Board board;
	TacticalClass & tactical = TheWorld().Tactical;
	static HouseClass house;

	// A lone hidden cell (a plot, fogged): uncovered and mapped; every
	// neighbour is hidden, so both pictures are -2.
	CellClass & lone = board.At(40, 40);
	lone.Flags = kPlot | kFogged;
	lone.AltFlags = 0;
	CellStruct at{40, 40};
	Check("lone: changed", DisplayClass::Instance.MapCell(&at, &house));
	CheckIs("lone: uncovered, the plot mark gone", lone.Flags, kEdge | kFogged);
	CheckIs("lone: mapped", lone.AltFlags, kMapped);
	CheckIs("lone: shroud picture", lone.Visibility, -2);
	CheckIs("lone: fog picture", lone.Foggedness, -2);
	Check("lone: registered", Registered(&lone));
	Check("lone: the invalid cell untouched", MapClass::InvalidCell.Flags == 0 && MapClass::InvalidCell.AltFlags == 0
		&& MapClass::InvalidCell.Visibility == 0 && MapClass::InvalidCell.Foggedness == 0);
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("lone, again: nothing changes", !DisplayClass::Instance.MapCell(&at, &house));
	CheckIs("lone, again: nothing registered", tactical.VisibleCellCount, 0);

	// Uncovered but not mapped counts as hidden: changed, mapped.
	CellClass & half = board.At(44, 40);
	half.Flags = kEdge;
	half.AltFlags = 0;
	half.Visibility = -2;
	half.Foggedness = -2;
	CellStruct halfAt{44, 40};
	Check("uncovered, unmapped: changed", DisplayClass::Instance.MapCell(&halfAt, &house));
	CheckIs("uncovered, unmapped: mapped now", half.AltFlags, kMapped);
	// Mapped but not uncovered too.
	CellClass & other = board.At(48, 40);
	other.Flags = 0;
	other.AltFlags = kMapped;
	other.Visibility = -2;
	other.Foggedness = -2;
	CellStruct otherAt{48, 40};
	Check("mapped, not uncovered: changed", DisplayClass::Instance.MapCell(&otherAt, &house));
	CheckIs("mapped, not uncovered: uncovered now", other.Flags, kEdge);
	// Both already, pictures right, but a picture stale: changed.
	other.Visibility = 5;
	Check("a stale shroud picture: changed", DisplayClass::Instance.MapCell(&otherAt, &house));
	CheckIs("a stale shroud picture: brought up to date", other.Visibility, -2);
}

void TestFogOfWar()
{
	Board board;
	World & world = TheWorld();
	static HouseClass house;
	world.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	// Newly uncovered under the fog of war: the fogged mark and objects
	// are cleaned.
	CellClass & foggy = board.At(30, 30);
	foggy.Flags = kFogged;
	destroyed = 0;
	foggy.FoggedObjects = List({new WatchedFog, new WatchedFog});
	CellStruct foggyAt{30, 30};
	DisplayClass::Instance.MapCell(&foggyAt, &house);
	CheckIs("fog of war: the fogged mark cleaned", foggy.Flags, kEdge);
	Check("fog of war: the fogged objects too", foggy.FoggedObjects == nullptr && destroyed == 2);
	// Uncovered before (only the map mark missing): changed, but nothing
	// cleaned.
	CellClass & seen = board.At(34, 30);
	seen.Flags = kEdge | kFogged;
	seen.AltFlags = 0;
	CellStruct seenAt{34, 30};
	Check("fog of war, uncovered before: changed", DisplayClass::Instance.MapCell(&seenAt, &house));
	CheckIs("fog of war, uncovered before: the fogged mark stays", seen.Flags, kEdge | kFogged);
	// Without the fog of war nothing is cleaned.
	world.Scenario.SpecialFlags = 0;
	CellClass & plain = board.At(38, 30);
	plain.Flags = kFogged;
	CellStruct plainAt{38, 30};
	DisplayClass::Instance.MapCell(&plainAt, &house);
	CheckIs("no fog of war: the fogged mark stays", plain.Flags, kEdge | kFogged);
}

void TestBlock()
{
	Board board;
	TacticalClass & tactical = TheWorld().Tactical;
	static HouseClass house;
	// A 5 x 5 block (60..64), all mapped and uncovered but the middle, the
	// pictures unset (77). Uncovering the middle: both its pictures -1,
	// NoFog and CenterRevealed. Each of its eight neighbours now has every
	// neighbour seen: picture -1, NoFog and CenterRevealed, and the cells
	// around it get their pictures; the outer ring keeps the board's edge.
	for (int y = 60; y <= 64; ++y) {
		for (int x = 60; x <= 64; ++x) {
			CellClass & cell = board.At(x, y);
			cell.AltFlags = kMapped;
			cell.Flags = kEdge;
			cell.Visibility = 77;
			cell.Foggedness = 77;
		}
	}
	CellClass & middle = board.At(62, 62);
	middle.Flags = kPlot;
	middle.AltFlags = 0;
	CellStruct middleAt{62, 62};
	++Unsorted::CurrentFrame;
	tactical.VisibleCellCount = 0;
	Check("block: the middle changes", DisplayClass::Instance.MapCell(&middleAt, &house));
	CheckIs("block: middle flags", middle.Flags, kEdge | kCenter);
	CheckIs("block: middle map flags", middle.AltFlags, kMapped | kNoFog);
	Check("block: middle pictures", middle.Visibility == -1 && middle.Foggedness == -1);
	bool inner = true;
	for (int y = 61; y <= 63; ++y) {
		for (int x = 61; x <= 63; ++x) {
			CellClass & cell = board.At(x, y);
			inner = inner && cell.Flags == (kEdge | kCenter) && cell.AltFlags == (kMapped | kNoFog)
				&& cell.Visibility == -1 && cell.Foggedness == -1 && Registered(&cell);
		}
	}
	Check("block: the inner ring is clear, both ways", inner);
	struct Edge
	{
		int X, Y, Picture;
	};
	Edge const edges[8] = {{62, 60, 1}, {60, 62, 8}, {64, 62, 2}, {62, 64, 4},
		{60, 60, 9}, {64, 60, 3}, {60, 64, 12}, {64, 64, 6}};
	for (Edge const & edge : edges) {
		CellClass & cell = board.At(edge.X, edge.Y);
		CheckIs("block: an outer shroud picture", cell.Visibility, edge.Picture);
		CheckIs("block: the same fog picture", cell.Foggedness, edge.Picture);
		Check("block: outer flags kept, registered", cell.Flags == kEdge && cell.AltFlags == kMapped && Registered(&cell));
	}
	CheckIs("block: 25 cells registered", tactical.VisibleCellCount, 25);
}

} // namespace

int main()
{
	TheWorld();
	RulesToTheEnd();
	TestLone();
	TestFogOfWar();
	TestBlock();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
