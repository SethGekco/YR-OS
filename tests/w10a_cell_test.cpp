// VERIFIES 0x547370 (IsometricTileTypeClass::GetShadowCells),
// VERIFIES 0x47D2B0 (CellClass::RecalcAttributes),
// VERIFIES 0x483620 (CellClass::CanTiberiumGrow),
// VERIFIES 0x7233A0 (TiberiumClass::RebuildGrowthQueue),
// VERIFIES 0x7235A0 (TiberiumClass::RegisterForGrowth),
// VERIFIES 0x480A80 (CellClass::ReduceTiberium),
// VERIFIES 0x480630 (CellClass::UpdateWallConnections),
// VERIFIES 0x480CB0 (CellClass::DamageWall),
// VERIFIES 0x586990 (MapClass::Update_Pathfinding_2) and
// VERIFIES 0x5868A0 (MapClass::Update_Pathfinding_In).
// Expected values worked out by hand from the pseudocode and the
// disassembly. The shadow-cell table's checksum comes from a small Python
// model that reads the 240 stores out of the pseudocode of 0x547370; the
// redraw rectangles are put together from the cell's own (already pinned)
// rectangle functions, with one worked out by hand; random results are
// compared with a second generator on the same seed.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "display/displayclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/priorityqueue.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "w18a_testqueue.h"

#include <cstring>

using namespace W10a;

namespace {

// The world and the type objects are made in main (after the library's own
// globals exist) and reached through these.
World * worldPointer = nullptr;
#define world (*worldPointer)

// A shape in memory, laid out as its file is: the header, then the frames'
// headers.
struct Shape
{
	SHPStruct Header;
	SHPFrame Frames[8];
};

// A tile type that counts how often its file is asked for (slot 39).
class CountingTile : public IsometricTileTypeClass
{
public:
	SHPStruct * GetImage() const override
	{
		++Asked;
		return Image;
	}
	mutable int Asked = 0;
};

struct Things
{
	// The overlay types by index: 0 to 3, 0x16 and 0x1A are the wall kinds
	// UpdateWallConnections knows; 4 is ore; 7 decides the land by itself
	// and is ore; 8 lies on railroad land; 9 is a plain overlay on road
	// land.
	OverlayTypeClass Overlays[0x20];
	OverlayTypeClass * OverlayItems[0x20];
	Shape WallShape;

	// Tile types by index: 0 to 29 unused (below every default tile set),
	// 30 a two-cell tile (road, flat; water, ramp 6), 31 a tunnel tile, 32
	// a tile with an animation, 33 a shadow caster, 34 a tile with an
	// extra picture.
	CountingTile Tiles[40];
	IsometricTileTypeClass * TileItems[40];
	TileFile RoadWater{2};
	TileFile Tunnel{1};
	TileFile Plain{1};
	TileFile Risen{1};

	TiberiumClass Ore;
	TiberiumClass * OreItems[1] = {&Ore};
};
Things * thingsPointer = nullptr;
#define overlays (thingsPointer->Overlays)
#define overlayItems (thingsPointer->OverlayItems)
#define wallShape (thingsPointer->WallShape)
#define tiles (thingsPointer->Tiles)
#define tileItems (thingsPointer->TileItems)
#define roadWater (thingsPointer->RoadWater)
#define tunnel (thingsPointer->Tunnel)
#define plain (thingsPointer->Plain)
#define risen (thingsPointer->Risen)
#define ore (thingsPointer->Ore)
#define oreItems (thingsPointer->OreItems)

void Setup()
{
	for (int i = 0; i < 0x20; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		overlayItems[i] = &overlays[i];
	}
	wallShape.Header.Type = 0;
	wallShape.Header.Width = 40;
	wallShape.Header.Height = 20;
	wallShape.Header.Frames = 8;
	for (int f = 0; f < 8; ++f) {
		wallShape.Frames[f].Left = static_cast<short>(2 * f + 1);
		wallShape.Frames[f].Top = static_cast<short>(3 * f + 2);
		wallShape.Frames[f].Width = static_cast<short>(4 * f + 3);
		wallShape.Frames[f].Height = static_cast<short>(5 * f + 4);
	}
	for (int wall : {0, 1, 2, 3, 0x16, 0x1A}) {
		overlays[wall].Wall = true;
		overlays[wall].Land = LandType::Wall;
		overlays[wall].DamageLevels = 3;
		overlays[wall].Strength = 100;
	}
	overlays[1].Image = &wallShape.Header;
	overlays[4].Tiberium = true;
	overlays[7].NoUseTileLandType = true;
	overlays[7].Tiberium = true;
	overlays[8].Land = LandType::Railroad;
	overlays[9].Land = LandType::Road;

	for (int i = 0; i < 40; ++i) {
		tiles[i].ArrayIndex = i;
		tileItems[i] = &tiles[i];
	}
	roadWater.Images[0].LandKind = 11; // Road
	roadWater.Images[0].RampKind = 0;
	roadWater.Images[1].LandKind = 9;  // Water
	roadWater.Images[1].RampKind = 6;
	tiles[30].Image = roadWater.AsImage();
	tunnel.Images[0].LandKind = 5;     // Tunnel
	tiles[31].Image = tunnel.AsImage();
	plain.Images[0].LandKind = 0;      // Clear
	tiles[32].Image = plain.AsImage();
	tiles[33].Image = plain.AsImage();
	// An extra picture rising 38 pixels above the cell's.
	risen.Images[0].Flags = 1;
	risen.Images[0].Y = 50;
	risen.Images[0].ExtraY = 12;
	tiles[34].Image = risen.AsImage();

	ore.ArrayIndex = 0;
	ore.Image = &overlays[4];
	ore.NumImages = 1;
	ore.NumFrames = 12;
	ore.GrowthPercentage = 0.5;
	ore.SpreadPercentage = 0.5;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	if (a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height) {
		return true;
	}
	std::printf("  got {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", a.X, a.Y, a.Width, a.Height, b.X, b.Y, b.Width, b.Height);
	return false;
}

CellStruct CellOf(PriorityQueueNode const * node)
{
	return CellStruct{static_cast<short>(node->Unknown00 & 0xFFFF), static_cast<short>((node->Unknown00 >> 16) & 0xFFFF)};
}

// --- 0x547370 --------------------------------------------------------------

void TestShadowCells()
{
	IsometricTileTypeClass tile;
	int * const sets = IsometricTileTypeClass::ShadowCasterSets;
	sets[0] = 100;
	sets[1] = sets[2] = sets[3] = sets[4] = 0;

	tile.ArrayIndex = 120;
	tile.ShadowCaster = false;
	Check("shadow: a tile that casts none", tile.GetShadowCells() == nullptr);
	tile.ShadowCaster = true;

	// Entry 20: (0, -1), (0, -1), (-1, -2), then two zero cells and the end.
	CellStruct const * cells = tile.GetShadowCells();
	Check("shadow: entry 20", cells != nullptr && cells[0].X == 0 && cells[0].Y == -1 && cells[1].X == 0 && cells[1].Y == -1
		&& cells[2].X == -1 && cells[2].Y == -2 && cells[3].X == 0 && cells[3].Y == 0 && cells[4].X == 0 && cells[4].Y == 0
		&& cells[5].X == 0x7FFF && cells[5].Y == 0x7FFF);
	CellStruct const * const table = cells - 20 * 6;

	tile.ArrayIndex = 100;
	Check("shadow: the set's first tile is entry 0", tile.GetShadowCells() == table);
	Check("shadow: entry 0 is empty", table[0].X == 0 && table[0].Y == 0 && table[5].X == 0x7FFF);
	tile.ArrayIndex = 127;
	cells = tile.GetShadowCells();
	Check("shadow: entry 27", cells == table + 27 * 6 && cells[0].X == 0 && cells[0].Y == -3 && cells[1].X == -1 && cells[1].Y == -3
		&& cells[2].X == -2 && cells[2].Y == -3 && cells[3].X == -3 && cells[3].Y == -2 && cells[4].X == 0 && cells[4].Y == 0);
	tile.ArrayIndex = 139;
	Check("shadow: the 40th tile is the last entry", tile.GetShadowCells() == table + 39 * 6);
	tile.ArrayIndex = 140;
	Check("shadow: the 41st tile is in no set", tile.GetShadowCells() == nullptr);
	tile.ArrayIndex = 99;
	Check("shadow: the tile before the set", tile.GetShadowCells() == nullptr);
	// Quirk kept: the places not used hold 0, so the tiles 0 to 39 count as
	// a set of their own.
	tile.ArrayIndex = 5;
	Check("shadow: an unused place is a set starting at tile 0", tile.GetShadowCells() == table + 5 * 6);
	// The second set; the first that fits wins.
	sets[1] = 300;
	tile.ArrayIndex = 326;
	cells = tile.GetShadowCells();
	Check("shadow: the second set, entry 26", cells == table + 26 * 6 && cells[1].X == 1 && cells[1].Y == -3 && cells[3].X == -2
		&& cells[3].Y == -3);
	sets[4] = 320;
	Check("shadow: the first fitting set wins", tile.GetShadowCells() == table + 26 * 6);
	sets[1] = 0;
	Check("shadow: the fifth place is looked at", tile.GetShadowCells() == table + 6 * 6);

	// Every entry: sum of (place + 1) * (31 X + 7 Y) over the 240 cells,
	// from the Python model.
	long long sum = 0;
	for (int i = 0; i < 240; ++i) {
		sum += static_cast<long long>(i + 1) * (table[i].X * 31 + table[i].Y * 7);
	}
	CheckIs("shadow: the whole table", sum, 6125914449LL);
	for (int i = 0; i < 5; ++i) {
		sets[i] = 0;
	}
}

// --- 0x483620, 0x7233A0, 0x7235A0 ------------------------------------------

void TestGrowth()
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	CellClass & cell = world.At(5, 5);
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 3;

	scenario.TiberiumGrowthEnabled = false;
	Check("grow: growth switched off", !cell.CanTiberiumGrow());
	scenario.TiberiumGrowthEnabled = true;
	Check("grow: ore on flat ground", cell.CanTiberiumGrow());
	cell.OverlayTypeIndex = -1;
	Check("grow: no overlay", !cell.CanTiberiumGrow());
	cell.OverlayTypeIndex = 9;
	Check("grow: an overlay that is no ore", !cell.CanTiberiumGrow());
	cell.OverlayTypeIndex = 4;
	cell.SlopeIndex = 1;
	Check("grow: not on a slope", !cell.CanTiberiumGrow());
	cell.SlopeIndex = 0;
	cell.OverlayData = 10;
	Check("grow: one below the last frame still grows", cell.CanTiberiumGrow());
	cell.OverlayData = 11;
	Check("grow: the last frame (NumFrames - 1) is full", !cell.CanTiberiumGrow());
	cell.OverlayData = 3;
	ore.GrowthPercentage = 0.00001;
	Check("grow: exactly 0.00001 grows", cell.CanTiberiumGrow());
	ore.GrowthPercentage = 0.0000099;
	Check("grow: below 0.00001 does not", !cell.CanTiberiumGrow());
	ore.GrowthPercentage = 0.5;

	// The growth bookkeeping: a queue for 8 nodes, a byte per surface
	// index ((11 + 4) * 4 * 2 = 120 on this map) and node slots.
	int const surface = SurfaceDataCount();
	std::vector<char> bytes(static_cast<std::size_t>(surface), 1);
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(surface + 8));
	TestQueue queue{};
	PriorityQueueNode * heap[9] = {};
	queue.Capacity = 9;
	queue.Nodes = heap;
	ore.GrowthLogic.Queue = &queue;
	ore.GrowthLogic.Nodes = nodes.data();
	ore.GrowthLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(bytes.data());

	// Ore that can grow on (5, 5) and (6, 4); full ore on (7, 5); ore on a
	// slope on (4, 6); another overlay on (6, 6).
	world.At(6, 4).OverlayTypeIndex = 4;
	world.At(6, 4).OverlayData = 0;
	world.At(7, 5).OverlayTypeIndex = 4;
	world.At(7, 5).OverlayData = 11;
	world.At(4, 6).OverlayTypeIndex = 4;
	world.At(4, 6).SlopeIndex = 2;
	world.At(6, 6).OverlayTypeIndex = 9;
	std::vector<CellStruct> expected;
	MapClass & map = MapClass::Instance;
	map.CellIteratorReset();
	for (CellClass * at = map.CellIteratorNext(); at != nullptr; at = map.CellIteratorNext()) {
		if (at->OverlayTypeIndex == 4 && at->SlopeIndex == 0 && at->OverlayData < 11) {
			expected.push_back(at->MapCoords);
		}
	}
	CheckIs("rebuild: the iterator reaches the two growing cells", static_cast<long long>(expected.size()), 2);

	ore.GrowthLogic.Count = 7;
	queue.Count = 2;
	heap[0] = &nodes[5];
	heap[1] = &nodes[6];
	heap[2] = &nodes[7];
	heap[3] = &nodes[8]; // past Count: not nulled
	ore.SpreadLogic.Count = 99; // the spread side is left alone
	ore.RebuildGrowthQueue();
	CheckIs("rebuild: two nodes used", ore.GrowthLogic.Count, 2);
	CheckIs("rebuild: two in the queue", queue.Count, 2);
	Check("rebuild: slot 0 nulled, the slot past the old count kept", heap[0] == nullptr && heap[3] == &nodes[8]);
	bool order = expected.size() == 2;
	for (std::size_t i = 0; order && i < 2; ++i) {
		CellStruct const got = CellOf(&nodes[i]);
		order = got.X == expected[i].X && got.Y == expected[i].Y && nodes[i].Key == 0.0f;
	}
	Check("rebuild: the cells in the map's order, key 0", order);
	Check("rebuild: the heap in insertion order", heap[1] == &nodes[0] && heap[2] == &nodes[1]);
	int set = 0;
	for (char byte : bytes) {
		set += byte != 0 ? 1 : 0;
	}
	CheckIs("rebuild: only the two cells' bytes are set", set, 2);
	Check("rebuild: the bytes by surface index",
		bytes[static_cast<std::size_t>(ToSurfaceIndex(CellStruct{5, 5}))] != 0 && bytes[static_cast<std::size_t>(ToSurfaceIndex(CellStruct{6, 4}))] != 0);
	CheckIs("rebuild: the spread side untouched", ore.SpreadLogic.Count, 99);
	ore.SpreadLogic.Count = 0;

	// RegisterForGrowth: a cell with 12 units or more is refused; whether
	// the cell holds ore, or is queued already, is not asked.
	scenario.Random = Randomizer(777u);
	Randomizer twin(777u);
	Unsorted::CurrentFrame = 1000;
	CellStruct const full{7, 5};
	ore.RegisterForGrowth(&full);
	Check("register: 12 units are refused", ore.GrowthLogic.Count == 2 && queue.Count == 2);
	world.At(7, 5).OverlayData = 10;
	ore.RegisterForGrowth(&full);
	int draw = twin.Random();
	if (draw < 0) {
		draw = -draw;
	}
	Check("register: 11 units are taken: key = frame + |draw| % 50", ore.GrowthLogic.Count == 3 && CellOf(&nodes[2]).X == 7
		&& CellOf(&nodes[2]).Y == 5 && nodes[2].Key == static_cast<float>(draw % 50 + 1000));
	Check("register: at the bottom of the heap", queue.Count == 3 && heap[3] == &nodes[2]);
	Check("register: the cell's byte", bytes[static_cast<std::size_t>(ToSurfaceIndex(full))] != 0);
	Check("register: one draw", scenario.Random.Random() == twin.Random());
	// A cell that is queued already is queued again; one without ore too.
	CellStruct const again{5, 5};
	ore.RegisterForGrowth(&again);
	(void)twin.Random();
	CellStruct const bare{7, 7};
	ore.RegisterForGrowth(&bare);
	(void)twin.Random();
	Check("register: no test for queued cells or for ore", ore.GrowthLogic.Count == 5 && queue.Count == 5
		&& CellOf(&nodes[3]).X == 5 && CellOf(&nodes[4]).X == 7);
	// A smaller key climbs to the top.
	Unsorted::CurrentFrame = -500;
	ore.RegisterForGrowth(&bare);
	(void)twin.Random();
	Check("register: a smaller key climbs to the top", queue.Count == 6 && heap[1] == &nodes[5]);
	Unsorted::CurrentFrame = 1000;
	// More than SurfaceDataCount() - 10 slots in use: rebuilt first.
	ore.GrowthLogic.Count = surface - 10;
	ore.RegisterForGrowth(&bare);
	(void)twin.Random();
	CheckIs("register: exactly at the limit nothing is rebuilt", ore.GrowthLogic.Count, surface - 9);
	ore.GrowthLogic.Count = surface - 9;
	queue.Count = 3;
	ore.RegisterForGrowth(&bare);
	(void)twin.Random();
	// The three cells that can grow now ((5, 5), (6, 4), (7, 5)) and the
	// new one.
	CheckIs("register: past the limit the queue is rebuilt first", ore.GrowthLogic.Count, 4);
	CheckIs("register: the rebuilt queue", queue.Count, 4);
	Check("register: the draws", scenario.Random.Random() == twin.Random());
	Unsorted::CurrentFrame = 100;
}

// --- 0x47D2B0 --------------------------------------------------------------

// The cell's three path-finder bytes.
bool Stored(int x, int y, int level, int passability)
{
	if (world.Entry(x, y).CellLevel == level && world.Entry(x, y).CellPassability == passability
		&& world.SubEntry(x, y).CellLevel == static_cast<unsigned char>(level)) {
		return true;
	}
	std::printf("  entry level %d passability %d, sub level %d\n", world.Entry(x, y).CellLevel, world.Entry(x, y).CellPassability,
		world.SubEntry(x, y).CellLevel);
	return false;
}

void TestRecalc()
{
	world.Reset();
	RulesClass & rules = world.Rules;
	CellClass & cell = world.At(5, 5);

	// The invalid cell: nothing at all.
	CellClass & invalid = MapClass::InvalidCell;
	invalid.MapCoords = CellStruct{5, 5};
	invalid.OverlayTypeIndex = 0;
	invalid.Land = LandType::Ice;
	invalid.RecalcAttributes(3);
	Check("recalc: the invalid cell is left alone", invalid.Land == LandType::Ice && world.Entry(5, 5).CellPassability == 0);
	invalid.OverlayTypeIndex = -1;

	// An overlay that decides the land by itself: a wall.
	cell.OverlayTypeIndex = 0;
	cell.Level = 2;
	cell.SlopeIndex = 4;
	cell.RecalcAttributes(7);
	Check("wall overlay: the land is the overlay's", cell.Land == LandType::Wall);
	Check("wall overlay: the level argument is not used on this path", cell.Level == 2);
	Check("wall overlay: without a tile the slope stays", cell.SlopeIndex == 4);
	Check("wall overlay: passability 2, level 2 stored", cell.Passability == 2 && Stored(5, 5, 2, 2));
	// With a tile the slope is the tile's ramp kind.
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 1;
	cell.RecalcAttributes(-1);
	Check("wall overlay: the tile's ramp kind", cell.SlopeIndex == 6 && cell.OverlayTypeIndex == 0);
	cell.IsoTileTypeIndex = 40; // at the count: not asked
	cell.SlopeIndex = 9;
	cell.RecalcAttributes(-1);
	Check("wall overlay: a tile index at the count is not asked", cell.SlopeIndex == 9 && cell.IsoTileTypeIndex == 40);
	// Railroad land decides as well.
	cell.IsoTileTypeIndex = 0xFFFF;
	cell.SlopeIndex = 0;
	cell.OverlayTypeIndex = 8;
	cell.RecalcAttributes(-1);
	Check("railroad overlay: the land is the overlay's", cell.Land == LandType::Railroad);
	// NoUseTileLandType: the overlay's land; ore of that kind leaves a
	// slope.
	cell.OverlayTypeIndex = 7;
	cell.OverlayData = 5;
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 0;
	cell.RecalcAttributes(-1);
	Check("own-land ore on flat ground stays", cell.OverlayTypeIndex == 7 && cell.OverlayData == 5 && cell.Land == LandType::Clear
		&& cell.SlopeIndex == 0);
	cell.SubTileIndex = 1;
	cell.RecalcAttributes(-1);
	Check("own-land ore on a slope goes", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0 && cell.SlopeIndex == 6
		&& cell.Land == LandType::Clear);
	Check("own-land ore gone: clear ground is passable", cell.Passability == 0 && Stored(5, 5, 2, 0));

	// CliffBackImpassability on the overlay path: 2 turns the land to
	// rock when one of the six cells behind stands four levels higher.
	world.Reset();
	cell.OverlayTypeIndex = 8;
	rules.CliffBackImpassability = 2;
	cell.RecalcAttributes(-1);
	Check("cliff: nothing higher behind", cell.Land == LandType::Railroad);
	static int const behind[6][2] = {{0, -1}, {-1, 0}, {2, 2}, {1, 1}, {-1, 1}, {1, -1}};
	for (int i = 0; i < 6; ++i) {
		CellClass & other = world.At(5 + behind[i][0], 5 + behind[i][1]);
		other.Level = 3;
		cell.RecalcAttributes(-1);
		bool const lower = cell.Land == LandType::Railroad;
		other.Level = 4;
		cell.RecalcAttributes(-1);
		Check("cliff: each of the six cells counts from four levels up", lower && cell.Land == LandType::Rock);
		other.Level = 0;
	}
	static int const beside[4][2] = {{1, 0}, {0, 1}, {-1, -1}, {2, 1}};
	for (int const * side : beside) {
		world.At(5 + side[0], 5 + side[1]).Level = 9;
	}
	cell.RecalcAttributes(-1);
	Check("cliff: the other neighbours do not count", cell.Land == LandType::Railroad);
	world.At(5, 4).Level = 4;
	cell.Level = 1;
	cell.RecalcAttributes(-1);
	Check("cliff: measured from the cell's own level", cell.Land == LandType::Railroad);
	cell.Level = 0;
	rules.CliffBackImpassability = 1;
	cell.RecalcAttributes(-1);
	Check("cliff: setting 1 changes nothing", cell.Land == LandType::Railroad);
	rules.CliffBackImpassability = 2;

	// No tile.
	cell.OverlayTypeIndex = -1;
	cell.SlopeIndex = 4;
	cell.Land = LandType::Water;
	cell.RecalcAttributes(5);
	Check("no tile: clear ground turned to rock by the cliff", cell.Land == LandType::Rock && cell.SlopeIndex == 0);
	Check("no tile: the level argument is not used", cell.Level == 0);
	Check("no tile: rock is impassable", cell.Passability == 6 && Stored(5, 5, 0, 6));
	world.At(5, 4).Level = 0;
	cell.RecalcAttributes(-1);
	Check("no tile, no cliff: clear ground", cell.Land == LandType::Clear && cell.Passability == 0);
	world.At(5, 4).Level = 4;
	cell.OverlayTypeIndex = 9;
	cell.RecalcAttributes(-1);
	Check("no tile: a plain overlay's land (road is not turned to rock)", cell.Land == LandType::Road);
	cell.OverlayTypeIndex = -1;
	cell.IsoTileTypeIndex = 40;
	cell.RecalcAttributes(-1);
	Check("no tile: an index at the count becomes 0xFFFF", cell.IsoTileTypeIndex == 0xFFFF && cell.Land == LandType::Rock);
	world.At(5, 4).Level = 0;
	rules.CliffBackImpassability = 0;

	// A tile that has no such cell: the cell loses its tile.
	world.Reset();
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 3;
	cell.Land = LandType::Water;
	cell.Level = 1;
	tiles[30].Asked = 0;
	cell.RecalcAttributes(6);
	Check("no such cell: the tile goes", cell.IsoTileTypeIndex == 0xFFFF && cell.SubTileIndex == 0 && cell.Land == LandType::Clear
		&& cell.SlopeIndex == 0 && cell.Level == 1);
	Check("no such cell: stored", Stored(5, 5, 1, 0));
	CheckIs("no such cell, flat: the file is asked for once", tiles[30].Asked, 1);
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 3;
	cell.SlopeIndex = 2;
	tiles[30].Asked = 0;
	cell.RecalcAttributes(-1);
	CheckIs("no such cell, sloped: asked a second time, loading", tiles[30].Asked, 2);
	Check("no such cell, sloped: the tile goes", cell.IsoTileTypeIndex == 0xFFFF && cell.SlopeIndex == 0);
	rules.CliffBackImpassability = 2;
	world.At(6, 6).Level = 5;
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 3;
	cell.RecalcAttributes(-1);
	Check("no such cell: the cliff rule turns the clear ground to rock", cell.Land == LandType::Rock && cell.Passability == 6);
	world.At(6, 6).Level = 0;
	rules.CliffBackImpassability = 0;

	// The tile's own land.
	world.Reset();
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 0;
	cell.SlopeIndex = 7;
	cell.RecalcAttributes(3);
	Check("tile: land and ramp from the tile file", cell.Land == LandType::Road && cell.SlopeIndex == 0);
	Check("tile: the level argument becomes the level", cell.Level == 3 && Stored(5, 5, 3, 0));
	Check("tile: a 30-pixel picture is no step taller", cell.unknown_11D == 0);
	cell.RecalcAttributes(-1);
	Check("tile: -1 keeps the level", cell.Level == 3);
	cell.Level = 0;
	cell.SubTileIndex = 1;
	cell.RecalcAttributes(-1);
	Check("tile: the second cell is water on ramp 6", cell.Land == LandType::Water && cell.SlopeIndex == 6 && cell.Passability == 4);
	cell.IsoTileTypeIndex = 34;
	cell.SubTileIndex = 0;
	cell.RecalcAttributes(-1);
	// 30 + 38 pixels: (68 - 30) / 15 = 2.
	Check("tile: an extra picture 38 pixels up is two steps", cell.unknown_11D == 2);

	// Overlays on a tile.
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 0;
	cell.OverlayTypeIndex = 9;
	cell.Land = LandType::Ice;
	cell.RecalcAttributes(-1);
	Check("tile + plain overlay: the tile's land", cell.Land == LandType::Road && cell.OverlayTypeIndex == 9);
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 3;
	cell.RecalcAttributes(-1);
	Check("tile + ore: tiberium land", cell.Land == LandType::Tiberium && cell.OverlayTypeIndex == 4 && cell.OverlayData == 3);
	// Ore whose overlay type names another land: that land (the first
	// thing the function stores) is not replaced.
	overlays[4].Land = LandType::Rough;
	cell.Land = LandType::Ice;
	cell.RecalcAttributes(-1);
	Check("tile + ore of a named land: the overlay's land stays", cell.Land == LandType::Rough);
	overlays[4].Land = LandType::Clear;
	cell.SubTileIndex = 1; // ramp 6
	cell.RecalcAttributes(-1);
	Check("tile + ore on ramp 5 or more: the ore goes", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0
		&& cell.Land == LandType::Water);
	// Ramps 1 to 4 keep ore.
	roadWater.Images[1].RampKind = 4;
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 3;
	cell.RecalcAttributes(-1);
	Check("tile + ore on ramp 4: the ore stays", cell.OverlayTypeIndex == 4 && cell.Land == LandType::Tiberium && cell.SlopeIndex == 4);
	roadWater.Images[1].RampKind = 6;

	// The cliff rule at the end: clear, water, beach and ice turn to
	// rock, road does not.
	world.Reset();
	rules.CliffBackImpassability = 2;
	world.At(4, 5).Level = 4;
	cell.IsoTileTypeIndex = 30;
	cell.SubTileIndex = 1;
	cell.RecalcAttributes(-1);
	Check("tile + cliff: water turns to rock", cell.Land == LandType::Rock && cell.Passability == 6);
	cell.SubTileIndex = 0;
	cell.RecalcAttributes(-1);
	Check("tile + cliff: road stays", cell.Land == LandType::Road);
	roadWater.Images[0].LandKind = 10; // Beach
	cell.RecalcAttributes(-1);
	bool const beach = cell.Land == LandType::Rock;
	roadWater.Images[0].LandKind = 1; // Ice
	cell.RecalcAttributes(-1);
	bool const ice = cell.Land == LandType::Rock;
	roadWater.Images[0].LandKind = 0; // Clear
	cell.RecalcAttributes(-1);
	bool const clear = cell.Land == LandType::Rock;
	roadWater.Images[0].LandKind = 14; // Rough
	cell.RecalcAttributes(-1);
	Check("tile + cliff: beach, ice and clear turn to rock, rough does not", beach && ice && clear && cell.Land == LandType::Rough);
	roadWater.Images[0].LandKind = 11;
	rules.CliffBackImpassability = 0;

	// A tunnel tile gets its tube: the four tiles of a set face 2, 4, 6, 0.
	world.Reset();
	int const tubesBefore = TubeClass::ArrayCount;
	cell.IsoTileTypeIndex = 31;
	IsometricTileTypeClass::Tunnels = 29; // tile 31 is the set's third
	cell.RecalcAttributes(-1);
	Check("tunnel: a tube is made", TubeClass::ArrayCount == tubesBefore + 1 && cell.Land == LandType::Tunnel
		&& cell.TubeIndex == tubesBefore);
	TubeClass * tube = TubeClass::ArrayCount > tubesBefore ? TubeClass::ArrayItems[tubesBefore] : nullptr;
	Check("tunnel: at the cell, facing 6", tube != nullptr && tube->EnterCell.X == 5 && tube->EnterCell.Y == 5 && tube->ExitFace == 6);
	cell.RecalcAttributes(-1);
	Check("tunnel: a cell with a tube gets no second one", TubeClass::ArrayCount == tubesBefore + 1);
	delete tube;
	cell.TubeIndex = -1;
	struct Case { int tunnels, track, dirt, dirtTrack, face; };
	// The four sets in the order they are tried; the first that holds the
	// tile decides.
	for (Case const & c : {Case{-9, 31, -9, -9, 2}, Case{-9, -9, 30, -9, 4}, Case{-9, -9, -9, 28, 0}, Case{31, 30, 29, 28, 2},
			Case{-9, 30, 29, 28, 4}, Case{-9, -9, 29, 28, 6}}) {
		IsometricTileTypeClass::Tunnels = c.tunnels;
		IsometricTileTypeClass::TrackTunnels = c.track;
		IsometricTileTypeClass::DirtTunnels = c.dirt;
		IsometricTileTypeClass::DirtTrackTunnels = c.dirtTrack;
		cell.TubeIndex = -1;
		cell.RecalcAttributes(-1);
		tube = TubeClass::ArrayCount > tubesBefore ? TubeClass::ArrayItems[tubesBefore] : nullptr;
		Check("tunnel: the set and the tile's place in it give the face", tube != nullptr && tube->ExitFace == c.face);
		delete tube;
	}
	IsometricTileTypeClass::Tunnels = 27; // 27 to 30: tile 31 is outside
	IsometricTileTypeClass::TrackTunnels = 32;
	IsometricTileTypeClass::DirtTunnels = -9;
	IsometricTileTypeClass::DirtTrackTunnels = -9;
	cell.TubeIndex = -1;
	cell.RecalcAttributes(-1);
	Check("tunnel: a tile in no set gets no tube", TubeClass::ArrayCount == tubesBefore && cell.TubeIndex == -1);
	cell.TubeIndex = static_cast<short>(tubesBefore); // at the count: no tube
	IsometricTileTypeClass::TrackTunnels = 31;
	cell.RecalcAttributes(-1);
	Check("tunnel: a tube index at the count is no tube", TubeClass::ArrayCount == tubesBefore + 1);
	delete TubeClass::ArrayItems[tubesBefore];
	IsometricTileTypeClass::Tunnels = -1;
	IsometricTileTypeClass::TrackTunnels = -1;
	IsometricTileTypeClass::DirtTunnels = -1;
	IsometricTileTypeClass::DirtTrackTunnels = -1;

	// The cells a shadow caster darkens: tile 33 as entry 27 of the table
	// ((0, -3), (-1, -3), (-2, -3), (-3, -2), then the zero cell).
	world.Reset();
	IsometricTileTypeClass::ShadowCasterSets[0] = 6;
	tiles[33].ShadowCaster = true;
	cell.IsoTileTypeIndex = 33;
	cell.RecalcAttributes(-1);
	unsigned const dark = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);
	Check("shadow caster: the four cells of the list", (world.At(5, 2).Flags & dark) != 0 && (world.At(4, 2).Flags & dark) != 0
		&& (world.At(3, 2).Flags & dark) != 0 && (world.At(2, 3).Flags & dark) != 0);
	int darkened = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			darkened += (world.At(x, y).Flags & dark) != 0 ? 1 : 0;
		}
	}
	CheckIs("shadow caster: no other cell (the zero cell ends the list)", darkened, 4);
	world.Reset();
	tiles[33].ShadowCaster = false;
	cell.IsoTileTypeIndex = 33;
	cell.RecalcAttributes(-1);
	Check("no shadow caster: nothing darkened", world.At(5, 2).Flags == 0);
	IsometricTileTypeClass::ShadowCasterSets[0] = 0;

	// The tile's animation, made once.
	world.Reset();
	static AnimTypeClass animType;
	animType.LoopCount = 3;
	animType.End = 4;
	animType.LoopEnd = 4;
	animType.MiddleFrameIndex = 2; // no Middle at the start
	AnimTypeClass * animItems[1] = {&animType};
	AnimTypeClass ** const savedAnimItems = AnimTypeClass::ArrayItems;
	int const savedAnimCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = animItems;
	AnimTypeClass::ArrayCount = 1;
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	Game::IsActive = true;       // so that the animation goes on the map
	Unsorted::ScenarioInit = 1;
	tiles[32].TileAnimIndex = 0;
	tiles[32].TileAttachesTo = 1;
	tiles[32].TileOffset = Point2D{30, 15};
	tiles[32].TileZAdjust = 77;
	cell.IsoTileTypeIndex = 32;
	cell.SubTileIndex = 0;
	cell.Level = 2;
	int const animsBefore = AnimClass::Array.Count;
	cell.RecalcAttributes(-1);
	Check("tile animation: not for another cell of the tile", AnimClass::Array.Count == animsBefore
		&& (cell.Flags & static_cast<unsigned>(CellFlag::AnimAttached)) == 0);
	tiles[32].TileAttachesTo = 0;
	cell.RecalcAttributes(-1);
	Check("tile animation: made, the cell flagged", AnimClass::Array.Count == animsBefore + 1
		&& (cell.Flags & static_cast<unsigned>(CellFlag::AnimAttached)) != 0);
	if (AnimClass::Array.Count == animsBefore + 1) {
		AnimClass * const anim = AnimClass::Array.Items[animsBefore];
		CoordStruct offset;
		world.Tactical.PixelToCoords(&offset, Point2D{30, 15});
		// The cell's centre, two levels up, moved by the pixel offset.
		Check("tile animation: where", anim->Location.X == offset.X + 5 * 256 + 128 && anim->Location.Y == offset.Y + 5 * 256 + 128
			&& anim->Location.Z == offset.Z + 2 * 104);
		Check("tile animation: its type, flags and ZAdjust", anim->Type == &animType && anim->UseCellLightConvert
			&& anim->DeleteOnMapCleanup && anim->ZAdjust == 77 && anim->AnimFlags == 0x1600u && anim->LoopDelay == 0);
		// Loop count -1 counts as 1: the type's LoopCount.
		Check("tile animation: the type's loop count", anim->RemainingIterations == 3);
		cell.RecalcAttributes(-1);
		Check("tile animation: only once per cell", AnimClass::Array.Count == animsBefore + 1);
		anim->Limbo();
		AnimClass::Array.Count = animsBefore;
		delete anim;
	}
	tiles[32].TileAnimIndex = -1;
	cell.Flags = 0;
	cell.RecalcAttributes(-1);
	Check("tile animation: a tile without one", AnimClass::Array.Count == animsBefore && cell.Flags == 0);
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	Unsorted::LevelHeight = savedLevelHeight;
	AnimTypeClass::ArrayItems = savedAnimItems;
	AnimTypeClass::ArrayCount = savedAnimCount;

	// A map without the path finder's arrays: nothing is stored (FIX
	// CellRecalcNoArrays; the executable writes through null).
	if constexpr (Fixes::Enabled) {
		world.Reset();
		MapClass & map = MapClass::Instance;
		map.LevelAndPassability = nullptr;
		map.LevelAndPassabilityStruct2pointer_70 = nullptr;
		cell.OverlayTypeIndex = 0;
		cell.RecalcAttributes(-1);
		Check("no arrays: the cell is still worked out", cell.Passability == 2 && cell.Land == LandType::Wall);
		map.LevelAndPassability = world.Entries;
		map.LevelAndPassabilityStruct2pointer_70 = world.Sub;
	}
}

// --- 0x480A80 --------------------------------------------------------------

void TestReduceTiberium()
{
	world.Reset();
	ScenarioClass & scenario = world.Scenario;
	scenario.TiberiumGrowthEnabled = true;
	scenario.SpecialFlags |= static_cast<unsigned>(ScenarioFlag::TiberiumSpreads);
	int const surface = SurfaceDataCount();
	std::vector<char> growBytes(static_cast<std::size_t>(surface), 0);
	std::vector<char> spreadBytes(static_cast<std::size_t>(surface), 0);
	std::vector<PriorityQueueNode> growNodes(static_cast<std::size_t>(surface + 8));
	std::vector<PriorityQueueNode> spreadNodes(static_cast<std::size_t>(surface + 8));
	TestQueue growQueue{};
	TestQueue spreadQueue{};
	PriorityQueueNode * growHeap[32] = {};
	PriorityQueueNode * spreadHeap[32] = {};
	growQueue.Capacity = 32;
	growQueue.Nodes = growHeap;
	spreadQueue.Capacity = 32;
	spreadQueue.Nodes = spreadHeap;
	ore.GrowthLogic = TiberiumLogic{};
	ore.GrowthLogic.Queue = &growQueue;
	ore.GrowthLogic.Nodes = growNodes.data();
	ore.GrowthLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(growBytes.data());
	ore.SpreadLogic = TiberiumLogic{};
	ore.SpreadLogic.Queue = &spreadQueue;
	ore.SpreadLogic.Nodes = spreadNodes.data();
	ore.SpreadLogic.CellIndexesWithTiberium = reinterpret_cast<bool *>(spreadBytes.data());

	CellClass & cell = world.At(5, 5);
	World::Forget();
	Check("reduce: no ore", cell.ReduceTiberium(5) == 0 && World::DirtyCount() == 0);
	cell.OverlayTypeIndex = 9;
	cell.OverlayData = 5;
	Check("reduce: an overlay that is no ore", cell.ReduceTiberium(5) == 0 && cell.OverlayData == 5 && World::DirtyCount() == 0);
	cell.OverlayTypeIndex = 4;
	Check("reduce: nothing asked for", cell.ReduceTiberium(0) == 0 && cell.ReduceTiberium(-3) == 0 && cell.OverlayData == 5);

	// Part of it: 6 units, 4 taken.
	Check("reduce: part of the ore", cell.ReduceTiberium(4) == 4 && cell.OverlayData == 1 && cell.OverlayTypeIndex == 4);
	Check("reduce: redrawn, the radar not told", World::DirtyCount() == 1 && World::RadarCount() == 0);
	Check("reduce: no queueing", ore.GrowthLogic.Count == 0 && ore.SpreadLogic.Count == 0);
	// Exactly what lies there less one: OverlayData 1 is 2 units, 2 > 1.
	Check("reduce: one unit of two", cell.ReduceTiberium(1) == 1 && cell.OverlayData == 0);

	// A cell with exactly 12 units is offered for growing first; quirk
	// kept: RegisterForGrowth looks at the cell while the 12 units still
	// lie there and refuses it, so nothing is queued.
	cell.OverlayData = 11;
	Check("reduce: from 12 units", cell.ReduceTiberium(2) == 2 && cell.OverlayData == 9);
	Check("reduce: the offer of a 12-unit cell is refused", ore.GrowthLogic.Count == 0);
	cell.OverlayData = 10;
	cell.ReduceTiberium(1);
	Check("reduce: 11 units are not offered", ore.GrowthLogic.Count == 0);

	// All of it: the answer is the old OverlayData, one less than the
	// units (quirk kept).
	world.Reset();
	World::Forget();
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 3;
	cell.Land = LandType::Tiberium;
	// The neighbours: (5, 4) north is queued already; the other seven are
	// legal cells and get queued.
	spreadBytes[static_cast<std::size_t>(ToSurfaceIndex(CellStruct{5, 4}))] = 1;
	spreadBytes[static_cast<std::size_t>(ToSurfaceIndex(CellStruct{5, 5}))] = 1;
	for (int f = 0; f < 8; ++f) {
		CellStruct const at{static_cast<short>(5 + Unsorted::AdjacentCell[f].X), static_cast<short>(5 + Unsorted::AdjacentCell[f].Y)};
		world.At(at.X, at.Y).OverlayTypeIndex = 4;
		world.At(at.X, at.Y).OverlayData = 5;
	}
	int const legal = [] {
		int count = 0;
		for (int f = 0; f < 8; ++f) {
			CellStruct const at{static_cast<short>(5 + Unsorted::AdjacentCell[f].X), static_cast<short>(5 + Unsorted::AdjacentCell[f].Y)};
			count += MapClass::Instance.CoordinatesLegal(at) ? 1 : 0;
		}
		return count;
	}();
	scenario.Random = Randomizer(99u);
	Check("reduce: all of it answers the old frame", cell.ReduceTiberium(4) == 3);
	Check("reduce: the overlay is gone and the cell worked out", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0
		&& cell.Land == LandType::Clear);
	Check("reduce: the radar is told", World::RadarHas(5, 5));
	Check("reduce: the cell leaves the spread bytes", spreadBytes[static_cast<std::size_t>(ToSurfaceIndex(CellStruct{5, 5}))] == 0);
	// Every legal neighbour but the one queued already.
	CheckIs("reduce: the neighbours are queued for spreading", ore.SpreadLogic.Count, legal - 1);
	Check("reduce: in facing order, north skipped", ore.SpreadLogic.Count >= 1 && CellOf(&spreadNodes[0]).X == 6
		&& CellOf(&spreadNodes[0]).Y == 4);
	CheckIs("reduce: one redraw", World::DirtyCount(), 1);
	// More than everything: the same.
	cell.OverlayTypeIndex = 4;
	cell.OverlayData = 2;
	Check("reduce: more than lies there", cell.ReduceTiberium(100) == 2 && cell.OverlayTypeIndex == -1);

	// The redraw rectangle: picture and shadow joined, only Y relative to
	// the view (quirk kept). Overlay 1 has a picture here; make it ore for
	// the moment.
	world.Reset();
	overlays[1].Tiberium = true;
	overlays[1].Wall = false;
	overlays[1].Land = LandType::Clear;
	ore.Image = &overlays[1];
	DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};
	cell.OverlayTypeIndex = 1;
	cell.OverlayData = 2;
	RectangleStruct picture;
	cell.GetContainingRect(&picture);
	RectangleStruct shadow;
	cell.ShapeRect(&shadow);
	RectangleStruct joined;
	Drawing::Union(&joined, picture, shadow);
	Check("reduce: the test's overlay has a picture and a shadow", picture.Width > 0 && shadow.Width > 0);
	World::Forget();
	cell.ReduceTiberium(1);
	Check("reduce: picture and shadow joined, X as it is, Y less the view's top", World::DirtyCount() == 1
		&& Same(World::Dirty(0), RectangleStruct{joined.X, joined.Y - 16, joined.Width, joined.Height}));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	overlays[1].Tiberium = false;
	overlays[1].Wall = true;
	overlays[1].Land = LandType::Wall;
	ore.Image = &overlays[4];
	ore.GrowthLogic = TiberiumLogic{};
	ore.SpreadLogic = TiberiumLogic{};
}

// --- 0x480630, 0x480CB0 ----------------------------------------------------

void PutWall(int x, int y, int kind, int data)
{
	CellClass & cell = world.At(x, y);
	cell.OverlayTypeIndex = kind;
	cell.OverlayData = static_cast<unsigned char>(data);
	cell.Land = LandType::Wall;
	cell.Passability = 2;
	cell.WallOwnerIndex = 3;
}

void TestWalls()
{
	world.Reset();
	World::Forget();
	CellClass & cell = world.At(5, 5);

	// A cell without walls around: the five cells are redrawn and told to
	// the radar, nothing else.
	cell.UpdateWallConnections(false);
	CheckIs("joins: five redraws", World::DirtyCount(), 5);
	Check("joins: north, east, south, west and the cell itself, in that order on the radar", World::RadarCount() == 5
		&& RadarClass::Instance.unknown_cells_1224.Items[0].Y == 4 && RadarClass::Instance.unknown_cells_1224.Items[1].X == 6
		&& RadarClass::Instance.unknown_cells_1224.Items[2].Y == 6 && RadarClass::Instance.unknown_cells_1224.Items[3].X == 4
		&& RadarClass::Instance.unknown_cells_1224.Items[4].X == 5 && RadarClass::Instance.unknown_cells_1224.Items[4].Y == 5);
	// The redraw is the cell's tile rectangle (no overlay): for (5, 4)
	// 60 x 30 with its left edge at 30 * (5 - 4) - 30 and its top at
	// 15 * (5 + 4) (the cell's corner).
	Check("joins: the first redraw is the northern cell's tile", Same(World::Dirty(0), RectangleStruct{0, 135, 60, 30}));
	World::Forget();
	cell.UpdateWallConnections(true);
	CheckIs("joins: skipSelf changes nothing visible", World::DirtyCount(), 5);

	// A wall of kind 1 on the cell with walls north and west: the joins
	// are worked out for every one of the five cells that holds a wall.
	PutWall(5, 5, 1, 0x10);
	PutWall(5, 4, 1, 0x0F);
	PutWall(4, 5, 1, 0);
	PutWall(4, 4, 2, 0); // another kind: does not join
	cell.UpdateWallConnections(false);
	// Bits: north 1, east 2, south 4, west 8.
	Check("joins: the cell joins north and west, the stage kept", cell.OverlayData == (0x10 | 1 | 8));
	Check("joins: the northern wall joins south only", world.At(5, 4).OverlayData == 4);
	Check("joins: the western wall joins east only", world.At(4, 5).OverlayData == 2);
	Check("joins: a cell that is not among the five is not touched", world.At(4, 4).OverlayData == 0);
	Check("joins: the walls keep their owner", cell.WallOwnerIndex == 3 && world.At(5, 4).WallOwnerIndex == 3);

	// The kinds that vanish at a stage.
	struct Gone { int kind; int data; bool gone; bool ownerReset; };
	for (Gone const & g : {Gone{2, 0x20, true, false}, Gone{2, 0x30, true, false}, Gone{2, 0x10, false, false},
			Gone{0x1A, 0x20, true, false}, Gone{0x1A, 0x30, true, false}, Gone{0, 0x10, true, true}, Gone{0, 0x20, true, true},
			Gone{0, 0x30, false, false}, Gone{1, 0x20, true, true}, Gone{1, 0x10, false, false}, Gone{0x16, 0x10, true, true},
			Gone{0x16, 0x20, true, true}, Gone{3, 0x10, true, true}, Gone{3, 0x20, false, false}}) {
		world.Reset();
		PutWall(5, 5, g.kind, g.data);
		for (int f = 0; f < 8; ++f) {
			world.At(5 + Unsorted::AdjacentCell[f].X, 5 + Unsorted::AdjacentCell[f].Y).BlockedNeighbours = 5;
		}
		cell.UpdateWallConnections(false);
		bool ok = g.gone ? (cell.OverlayTypeIndex == -1 && cell.OverlayData == 0) : (cell.OverlayTypeIndex == g.kind && cell.OverlayData == g.data);
		ok = ok && cell.WallOwnerIndex == (g.ownerReset ? -1 : 3);
		// A wall that went: the cell is passable again and the eight
		// neighbours count one blocked neighbour less.
		ok = ok && cell.Passability == (g.gone ? 0 : 2);
		ok = ok && world.At(5, 4).BlockedNeighbours == (g.gone ? 4 : 5) && world.At(6, 6).BlockedNeighbours == (g.gone ? 4 : 5);
		if (!ok) {
			std::printf("  kind %d data 0x%X: overlay %d data 0x%X owner %d passability %d blocked %d\n", g.kind, g.data,
				cell.OverlayTypeIndex, cell.OverlayData, cell.WallOwnerIndex, cell.Passability, world.At(5, 4).BlockedNeighbours);
		}
		Check("joins: the kinds that vanish at a stage", ok);
	}
	// With joins left the stage byte is not one of the vanishing values.
	world.Reset();
	PutWall(5, 5, 3, 0x10);
	PutWall(5, 4, 3, 0);
	cell.UpdateWallConnections(false);
	Check("joins: a join keeps the wall", cell.OverlayTypeIndex == 3 && cell.OverlayData == 0x11);
	// A passability change without a removal: no neighbour counts change.
	world.Reset();
	PutWall(5, 5, 1, 0);
	cell.Passability = 0; // stale: becomes 2
	world.At(5, 4).BlockedNeighbours = 5;
	cell.UpdateWallConnections(false);
	Check("joins: a changed passability alone leaves the neighbour counts", cell.Passability == 2 && world.At(5, 4).BlockedNeighbours == 5);

	// DamageWall.
	world.Reset();
	World::Forget();
	ScenarioClass & scenario = world.Scenario;
	Check("damage: no overlay", !cell.DamageWall(500) && World::DirtyCount() == 0);
	cell.OverlayTypeIndex = 9;
	Check("damage: no wall", !cell.DamageWall(500));

	// Too weak a hit gets through only when a number drawn from 0 to the
	// Strength is below it.
	PutWall(5, 5, 1, 0);
	scenario.Random = Randomizer(4321u);
	Randomizer twin(4321u);
	int through = 0;
	bool agree = true;
	for (int i = 0; i < 40; ++i) {
		cell.OverlayData = 0;
		bool const expected = twin.RandomRanged(0, 100) < 50;
		// One stage of three: the wall stays (false) either way, but only
		// a hit that got through moved the stage.
		bool const result = cell.DamageWall(50);
		agree = agree && !result && (cell.OverlayData == 0x10) == expected;
		through += expected ? 1 : 0;
	}
	Check("damage: a weak hit goes by the draw", agree && through > 5 && through < 35);
	Check("damage: one draw per weak hit", scenario.Random.Random() == twin.Random());
	// At the Strength or above, during scenario setup, and for -1: no draw.
	cell.OverlayData = 0;
	Check("damage: a hit of the wall's Strength needs no draw", !cell.DamageWall(100) && cell.OverlayData == 0x10
		&& scenario.Random.Random() == twin.Random());
	Unsorted::ScenarioInit = 1;
	cell.OverlayData = 0;
	Check("damage: no draw during scenario setup", !cell.DamageWall(1) && cell.OverlayData == 0x10
		&& scenario.Random.Random() == twin.Random());
	Unsorted::ScenarioInit = 0;

	// The first stage of a wall alone: redrawn (picture and shadow joined,
	// only Y view-relative), the wall stays.
	world.Reset();
	PutWall(5, 5, 1, 0);
	DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};
	RectangleStruct picture;
	cell.GetContainingRect(&picture);
	RectangleStruct shadow;
	cell.ShapeRect(&shadow);
	RectangleStruct joined;
	Drawing::Union(&joined, picture, shadow);
	World::Forget();
	Check("damage: the first stage, the wall stays", !cell.DamageWall(100) && cell.OverlayData == 0x10 && cell.OverlayTypeIndex == 1);
	Check("damage: one redraw of the old picture", World::DirtyCount() == 1
		&& Same(World::Dirty(0), RectangleStruct{joined.X, joined.Y - 16, joined.Width, joined.Height}));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};

	// The last stage (DamageLevels 3: stage 2) without joins: the wall
	// goes; whole neighbours of the same kind take 200 first.
	world.Reset();
	PutWall(5, 5, 1, 0x10);
	PutWall(5, 4, 1, 0);    // north: whole, same kind: hit
	PutWall(6, 5, 1, 0x18); // east: damaged already: not hit (a stale join west)
	PutWall(5, 6, 2, 0);    // south: another kind: not hit
	PutWall(6, 6, 1, 0);    // diagonal: not hit
	for (int f = 0; f < 8; ++f) {
		world.At(5 + Unsorted::AdjacentCell[f].X, 5 + Unsorted::AdjacentCell[f].Y).BlockedNeighbours = 5;
	}
	World::Forget();
	Check("damage: the last stage removes the wall", cell.DamageWall(100));
	Check("damage: the cell is clear again", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0 && cell.WallOwnerIndex == -1
		&& cell.Passability == 0 && cell.Land == LandType::Clear);
	Check("damage: the whole northern wall of the same kind took a hit", (world.At(5, 4).OverlayData & 0xF0) == 0x10);
	Check("damage: the damaged, the other kind and the diagonal did not", (world.At(6, 5).OverlayData & 0xF0) == 0x10
		&& (world.At(5, 6).OverlayData & 0xF0) == 0 && (world.At(6, 6).OverlayData & 0xF0) == 0);
	// The four neighbours were told, and each works out the joins of the
	// five cells around it: the east wall no longer joins west (bit 8) but
	// joins the diagonal wall south of it (bit 4), which joins it north
	// (bit 1); the north wall joins nothing.
	Check("damage: the neighbours' joins are worked out again", world.At(6, 5).OverlayData == 0x14
		&& world.At(6, 6).OverlayData == 0x01 && world.At(5, 4).OverlayData == 0x10);
	Check("damage: the eight neighbours count one blocked neighbour less", world.At(5, 4).BlockedNeighbours == 4
		&& world.At(6, 6).BlockedNeighbours == 4 && world.At(4, 4).BlockedNeighbours == 4);
	Check("damage: the radar is told", World::RadarHas(5, 5));

	// The last stage with a join left: the wall stays.
	world.Reset();
	PutWall(5, 5, 1, 0x11);
	Check("damage: the last stage with a join keeps the wall", !cell.DamageWall(100) && cell.OverlayTypeIndex == 1
		&& cell.OverlayData == 0x21);
	// Past the last stage: gone whatever the joins.
	cell.OverlayData = 0x21;
	Check("damage: past the last stage the wall goes", cell.DamageWall(100) && cell.OverlayTypeIndex == -1);
	// -1 removes at once, without a draw.
	world.Reset();
	PutWall(5, 5, 1, 0x03);
	scenario.Random = Randomizer(5u);
	Randomizer five(5u);
	Check("damage: -1 removes the wall at any stage", cell.DamageWall(-1) && cell.OverlayTypeIndex == -1
		&& scenario.Random.Random() == five.Random());
	// A wall of two stages never passes damage on.
	world.Reset();
	overlays[1].DamageLevels = 2;
	PutWall(5, 5, 1, 0);
	PutWall(5, 4, 1, 0);
	Check("damage: a two-stage wall at its last stage", cell.DamageWall(100) && cell.OverlayTypeIndex == -1);
	Check("damage: two stages pass nothing on", (world.At(5, 4).OverlayData & 0xF0) == 0);
	overlays[1].DamageLevels = 3;

	// LIBRARY Delta6 (Phobos 0.5): [CombatDamage] AdjacentWallDamage= is
	// the neighbours' hit: 0 (under Strength=100, never by chance) leaves
	// the north wall whole, -1 knocks it down; Delta 5 reads none (200).
	struct WallCase
	{
		Library::Id Series;
		char const * Value;
		int NorthData;
		int NorthType;
		char const * What;
	};
	for (WallCase const c : {WallCase{Library::Id::Delta5, "0", 0x10, 1, "delta5 AdjacentWallDamage=0: 200 still"},
			 WallCase{Library::Id::Delta6, "0", 0x00, 1, "delta6 AdjacentWallDamage=0: the north wall whole"},
			 WallCase{Library::Id::Delta6, "-1", 0x00, -1, "delta6 AdjacentWallDamage=-1: the north wall down"}}) {
		CCINIClass rules;
		rules.WriteString("CombatDamage", "AdjacentWallDamage", c.Value);
		Library::Clear();
		Library::Select(c.Series);
		Library::Read_General(&rules);
		world.Reset();
		PutWall(5, 5, 1, 0x10);
		PutWall(5, 4, 1, 0);
		// (With -1 the north wall's going works out this one's joins,
		// which takes overlay 1 at stage 2 away first: gamemd's
		// UpdateWallConnections, so DamageWall answers no; the wall is
		// gone either way.)
		cell.DamageWall(100);
		Check(c.What, cell.OverlayTypeIndex == -1 && (world.At(5, 4).OverlayData & 0xF0) == c.NorthData
			&& world.At(5, 4).OverlayTypeIndex == c.NorthType);
	}
	Library::Clear();
}

// --- 0x586990, 0x5868A0 ----------------------------------------------------

void TestPathfinding2()
{
	MapClass & map = MapClass::Instance;
	// Stale cells: a wall whose passability was never worked out on
	// (5, 5), (6, 5) and (7, 5), and on (0, 0), which is outside the usable
	// area.
	auto const stale = [] {
		world.Reset();
		static int const cells[4][2] = {{5, 5}, {6, 5}, {7, 5}, {0, 0}};
		for (int const * at : cells) {
			world.At(at[0], at[1]).OverlayTypeIndex = 0;
			world.At(at[0], at[1]).Passability = 0;
			world.SubEntry(at[0], at[1]).word_0[0] = 55;
		}
	};

	stale();
	DynamicVectorClass<CellStruct> list;
	list.AddItem(CellStruct{5, 5});
	list.AddItem(CellStruct{0, 0});
	list.AddItem(CellStruct{6, 5});
	map.Update_Pathfinding_2(list);
	Check("pathfinding 2: the listed cells are worked out afresh", world.At(5, 5).Passability == 2 && world.At(6, 5).Passability == 2
		&& world.Entry(5, 5).CellPassability == 2);
	// (Its subzone number does change: the recalculation renumbers the
	// whole block around a listed cell.)
	Check("pathfinding 2: a cell that is not listed is not", world.At(7, 5).Passability == 0);
	Check("pathfinding 2: a cell outside the usable area is passed over", world.At(0, 0).Passability == 0
		&& world.SubEntry(0, 0).word_0[0] == 55);
	// The stale subzone number is gone; a wall belongs to no subzone the
	// number 55 named, and the cells around were numbered anew.
	Check("pathfinding 2: the old subzone numbers are gone", world.SubEntry(5, 5).word_0[0] != 55
		&& world.SubEntry(6, 5).word_0[0] != 55);
	Check("pathfinding 2: the subzones around are numbered", world.SubEntry(5, 4).word_0[0] != 0);
	// An empty list does nothing.
	stale();
	DynamicVectorClass<CellStruct> empty;
	map.Update_Pathfinding_2(empty);
	Check("pathfinding 2: an empty list", world.At(5, 5).Passability == 0 && world.SubEntry(5, 5).word_0[0] == 55);

	// The rectangle form: every cell of it.
	stale();
	map.Update_Pathfinding_In(RectangleStruct{5, 5, 2, 1});
	Check("pathfinding in: both cells of a 2 x 1 rectangle", world.At(5, 5).Passability == 2 && world.At(6, 5).Passability == 2
		&& world.At(7, 5).Passability == 0);
	stale();
	map.Update_Pathfinding_In(RectangleStruct{6, 4, 2, 2});
	Check("pathfinding in: a 2 x 2 rectangle", world.At(6, 5).Passability == 2 && world.At(7, 5).Passability == 2
		&& world.At(5, 5).Passability == 0);
	stale();
	map.Update_Pathfinding_In(RectangleStruct{5, 5, 0, 3});
	Check("pathfinding in: an empty rectangle", world.At(5, 5).Passability == 0);
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	Setup();
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x20);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, tileItems, 40);
	TiberiumClass ** const savedOre = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = oreItems;
	TiberiumClass::Array.Count = 1;

	TestShadowCells();
	TestGrowth();
	TestRecalc();
	TestReduceTiberium();
	TestWalls();
	TestPathfinding2();

	TiberiumClass::Array.Items = savedOre;
	TiberiumClass::Array.Count = savedOreCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
