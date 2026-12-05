// RMG::ApplyCornersAround (wave 26, w26c13): the corner grid laid onto the
// live map round a cell.
// VERIFIES 0x6B2F30
//
// Expected values by hand from the disassembly: which cells are reshaped
// (CanReshapeOccupied, a Changed corner, corners within a level), their
// levels, slopes and tiles, the objects marked up, down and put on the
// ground in order (with the cell's level at each call), the smudge cells
// cleared, the fogged objects cleared on a level change only, the
// window's ends, the radar's cells, the grid freed. The redraw rectangles
// are put together from the cell's own (already pinned) GetTileRect
// 0x47FF80 and Drawing::Union 0x487F40 in the executable's order; the
// first is checked by hand for its Y-only view shift and for the empty
// case.
//
// The world's map is W10a's (legal cells: 4 < x + y <= 26, x and y less
// than 4 apart). MapCoordBounds is the game's shape (Left = Top = 1), the
// grid 15 x 15 corners (CornerLeft = CornerTop = 1): grid corner (gx, gy)
// is the top corner of cell (gx + 1, gy + 1). The tile types: ClearTile 1,
// RampBase 2 (slope k: tile 1 + k), each tile's one cell the ramp kind of
// its slope, so RecalcAttributes and SetupLAT keep slopes 0 and 5 to 19.
#include "w10a_world.h"

#include "mapseed/rmgcells.h"
#include "object/objectclass.h"
#include "smudge/smudgetypeclass.h"

#include <string>
#include <vector>

namespace {

using W10a::Check;

W10a::World * worldPointer = nullptr;
#define world (*worldPointer)

std::vector<std::string> Events;

// An object standing on a cell: a live unit (or what `kind` says); its
// slot 73 and 115 calls logged with the cell's level at the time.
struct Mover : ObjectClass
{
	Mover(AbstractType kind, CellClass * home, int id) : Kind(kind), Home(home), Id(id)
	{
		IsAlive = true;
	}
	AbstractType WhatAmI() const override
	{
		return Kind;
	}
	bool Mark(MarkType mark) override
	{
		Events.push_back(std::string(mark == MarkType::Up ? "up " : mark == MarkType::Down ? "down " : "mark ")
			+ std::to_string(Id) + " L" + std::to_string(Home->Level));
		return true;
	}
	void SetHeight(int height) override
	{
		Events.push_back("height " + std::to_string(Id) + " " + std::to_string(height) + " L" + std::to_string(Home->Level));
	}
	AbstractType Kind;
	CellClass * Home;
	int Id;
};

// The tile and smudge types (never deleted).
struct Types
{
	IsometricTileTypeClass Tiles[24];
	IsometricTileTypeClass * TileItems[24];
	W10a::TileFile Files[20];
	SmudgeTypeClass Smudges[2];
	SmudgeTypeClass * SmudgeItems[2];
};

Types * types = nullptr;

void MakeTypes()
{
	types = new Types;
	for (int k = 0; k < 20; ++k) {
		types->Files[k].Images[0].RampKind = static_cast<unsigned char>(k);
		types->Files[k].Images[0].LandKind = 0;
	}
	for (int i = 0; i < 24; ++i) {
		int const slope = i >= 2 && i <= 20 ? i - 1 : 0;
		types->Tiles[i].ArrayIndex = i;
		types->Tiles[i].Morphable = true;
		types->Tiles[i].Image = types->Files[slope].AsImage();
		types->TileItems[i] = &types->Tiles[i];
	}
	types->Smudges[0].Width = 2;
	types->Smudges[0].Height = 2;
	types->Smudges[1].Width = 1;
	types->Smudges[1].Height = 1;
	types->SmudgeItems[0] = &types->Smudges[0];
	types->SmudgeItems[1] = &types->Smudges[1];
}

int Tile(int slope)
{
	return slope == 0 ? 1 : 1 + slope;
}

// A fresh grid, every corner at `height`.
void Grid(int height)
{
	RMG::CornerLeft = 1;
	RMG::CornerTop = 1;
	RMG::CornerColumns = 15;
	RMG::CornerRows = 15;
	RMG::Corners = new RMGCornerStruct[15 * 15]();
	for (int i = 0; i < 15 * 15; ++i) {
		RMG::Corners[i].Height = height;
	}
}

void Raise(int gx, int gy, int height)
{
	RMGCornerStruct & corner = RMG::Corners[15 * gy + gx];
	corner.Height = height;
	corner.Changed = true;
}

// Every cell bare (W10a's Reset), no smudge, no fogged objects.
void Clean()
{
	world.Reset();
	for (int y = 0; y < W10a::World::Side; ++y) {
		for (int x = 0; x < W10a::World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.SmudgeTypeIndex = -1;
			cell.SmudgeData = 0;
			delete cell.FoggedObjects;
			cell.FoggedObjects = nullptr;
		}
	}
	W10a::World::Forget();
	Events.clear();
}

RectangleStruct Rect(int x, int y)
{
	RectangleStruct rect;
	world.At(x, y).GetTileRect(&rect);
	return rect;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	if (a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height) {
		return true;
	}
	std::printf("  got {%d, %d, %d, %d}, expected {%d, %d, %d, %d}\n", a.X, a.Y, a.Width, a.Height, b.X, b.Y, b.Width,
		b.Height);
	return false;
}

bool Shaped(int x, int y, int level, int slope)
{
	CellClass const & cell = world.At(x, y);
	if (cell.Level == level && cell.SlopeIndex == slope && cell.IsoTileTypeIndex == Tile(slope)) {
		return true;
	}
	std::printf("  (%d, %d): level %d slope %d tile %d\n", x, y, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex);
	return false;
}

bool Untouched(int x, int y)
{
	CellClass const & cell = world.At(x, y);
	return cell.Level == 0 && cell.SlopeIndex == 0 && cell.IsoTileTypeIndex == 0xFFFF;
}

// The first redraw rectangle: the cells' rectangles (old, joined with the
// new for a matched slope) joined in the order they were reshaped, Y only
// moved into the view.
struct Joined
{
	void Add(RectangleStruct const & before, RectangleStruct const * after)
	{
		RectangleStruct covered = before;
		if (after != nullptr) {
			Drawing::Union(&covered, before, *after);
		}
		Drawing::Union(&All, All, covered);
	}
	RectangleStruct Shown() const
	{
		return RectangleStruct{All.X, All.Y - DSurface::ViewBounds.Y, All.Width, All.Height};
	}
	RectangleStruct All{0, 0, 0, 0};
};

std::string Joined_Events(std::vector<std::string> const & list)
{
	std::string out;
	for (std::string const & line : list) {
		out += line + "\n";
	}
	return out;
}

// ---- the cases ---------------------------------------------------------------

// One corner raised a level (four ramps round it, 5 to 8) and a second one
// whose fourth cell holds a building; a LAT cell in the box and one
// outside it.
void TestRaisedCorner()
{
	MapClass & map = MapClass::Instance;
	Clean();
	Grid(0);
	Raise(6, 6, 15);   // the bottom corner of (6, 6): cells (6, 6), (7, 6), (6, 7), (7, 7)
	Raise(10, 10, 15); // cells (10, 10), (11, 10), (10, 11), (11, 11)
	CellClass & first = world.At(6, 6);
	first.Level = 2;
	first.FoggedObjects = new DynamicVectorClass<FoggedObjectClass *>;
	first.SmudgeTypeIndex = 0; // 2 x 2, its cell 1: from (5, 6)
	first.SmudgeData = 1;
	world.At(5, 6).SmudgeTypeIndex = 0;
	world.At(5, 7).SmudgeTypeIndex = 0;
	world.At(6, 7).SmudgeTypeIndex = 0;
	world.At(4, 6).SmudgeTypeIndex = 0;
	world.At(7, 7).SmudgeTypeIndex = 1; // 1 x 1
	world.At(7, 7).SmudgeData = 0;
	CellClass & second = world.At(7, 6);
	second.FoggedObjects = new DynamicVectorClass<FoggedObjectClass *>;
	world.At(10, 10).Level = 3;
	// The LAT cells: slope 9 under the tile of slope 7.
	for (CellStruct const at : {CellStruct{8, 8}, CellStruct{13, 12}}) {
		world.At(at.X, at.Y).SlopeIndex = 9;
		world.At(at.X, at.Y).IsoTileTypeIndex = Tile(7);
	}
	// Twelve units on (6, 6) (past the list's first ten), one on (7, 7);
	// a building and a unit on (11, 11).
	std::vector<Mover *> movers;
	for (int i = 0; i < 12; ++i) {
		movers.push_back(new Mover(AbstractType::Unit, &first, i));
	}
	for (int i = 0; i < 12; ++i) {
		movers[static_cast<std::size_t>(i)]->NextObject = i < 11 ? movers[static_cast<std::size_t>(i) + 1] : nullptr;
	}
	first.FirstObject = movers[0];
	Mover lone(AbstractType::Unit, &world.At(7, 7), 20);
	world.At(7, 7).FirstObject = &lone;
	Mover building(AbstractType::Building, &world.At(11, 11), 30);
	Mover guard(AbstractType::Unit, &world.At(11, 11), 31);
	building.NextObject = &guard;
	world.At(11, 11).FirstObject = &building;
	map.LowestLevel = 4;

	CellStruct const order[7] = {{6, 6}, {7, 6}, {6, 7}, {7, 7}, {10, 10}, {11, 10}, {10, 11}};
	RectangleStruct before[7];
	for (int i = 0; i < 7; ++i) {
		before[i] = Rect(order[i].X, order[i].Y);
	}
	RectangleStruct const latBefore = Rect(8, 8);

	Check("raised corner: true", RMG::ApplyCornersAround(false, CellStruct{6, 6}));

	Check("raised corner: the grid freed", RMG::Corners == nullptr);
	Check("raised corner: (6, 6) slope 5, level 2 to 0", Shaped(6, 6, 0, 5));
	Check("raised corner: (7, 6) slope 6", Shaped(7, 6, 0, 6));
	Check("raised corner: (6, 7) slope 8", Shaped(6, 7, 0, 8));
	Check("raised corner: (7, 7) slope 7", Shaped(7, 7, 0, 7));
	Check("raised corner: (10, 10) slope 5, level 3 to 0", Shaped(10, 10, 0, 5));
	Check("raised corner: (11, 10) slope 6", Shaped(11, 10, 0, 6));
	Check("raised corner: (10, 11) slope 8", Shaped(10, 11, 0, 8));
	Check("raised corner: (11, 11) with a building untouched", Untouched(11, 11));
	Check("raised corner: the fogged objects cleared on the level change only",
		first.FoggedObjects == nullptr && second.FoggedObjects != nullptr);
	Check("raised corner: the lowest level told (4 to 0)", map.LowestLevel == 0);
	Check("raised corner: the 2 x 2 smudge from (5, 6) and the 1 x 1 cleared",
		world.At(5, 6).SmudgeTypeIndex == -1 && world.At(6, 6).SmudgeTypeIndex == -1 && world.At(5, 7).SmudgeTypeIndex == -1
			&& world.At(6, 7).SmudgeTypeIndex == -1 && world.At(7, 7).SmudgeTypeIndex == -1
			&& world.At(4, 6).SmudgeTypeIndex == 0);

	std::vector<std::string> expected;
	for (int i = 0; i < 12; ++i) {
		expected.push_back("up " + std::to_string(i) + " L2");
	}
	for (int i = 0; i < 12; ++i) {
		expected.push_back("down " + std::to_string(i) + " L0");
		expected.push_back("height " + std::to_string(i) + " 0 L0");
	}
	expected.push_back("up 20 L0");
	expected.push_back("down 20 L0");
	expected.push_back("height 20 0 L0");
	Check("raised corner: the objects up, then down and on the ground, in order",
		Joined_Events(Events) == Joined_Events(expected));

	bool radar = W10a::World::RadarCount() == 7;
	for (CellStruct const at : order) {
		radar = radar && W10a::World::RadarHas(at.X, at.Y);
	}
	Check("raised corner: the seven cells told to the radar", radar);

	// The LAT cells: the one in the box (5 .. 12) gets its tile again, the
	// one outside keeps the wrong one.
	Check("raised corner: the LAT cell in the box", world.At(8, 8).IsoTileTypeIndex == Tile(9));
	Check("raised corner: the LAT cell outside the box", world.At(13, 12).IsoTileTypeIndex == Tile(7));

	Joined joined;
	for (int i = 0; i < 7; ++i) {
		RectangleStruct const after = Rect(order[i].X, order[i].Y);
		joined.Add(before[i], &after);
	}
	RectangleStruct latBoth;
	RectangleStruct const latAfter = Rect(8, 8);
	Drawing::Union(&latBoth, latBefore, latAfter);
	RectangleStruct const latShown{latBoth.X - DSurface::ViewBounds.X, latBoth.Y - DSurface::ViewBounds.Y, latBoth.Width,
		latBoth.Height};
	Check("raised corner: two redraw rectangles", W10a::World::DirtyCount() == 2);
	if (W10a::World::DirtyCount() == 2) {
		Check("raised corner: the cells' rectangle, Y in the view", Same(W10a::World::Dirty(0), joined.Shown()));
		Check("raised corner: the LAT cell's, X and Y in the view", Same(W10a::World::Dirty(1), latShown));
	}
	// By hand: X is the cells' own (not moved by ViewBounds.X 2000).
	Check("raised corner: X not moved", W10a::World::Dirty(0).X == joined.All.X && W10a::World::Dirty(0).X > -1000);

	first.FirstObject = nullptr;
	world.At(7, 7).FirstObject = nullptr;
	world.At(11, 11).FirstObject = nullptr;
	for (Mover * mover : movers) {
		mover->NextObject = nullptr;
		delete mover;
	}
	lone.NextObject = nullptr;
	building.NextObject = nullptr;
}

// Every corner at a level, one raised to two: the four cells at level 1.
void TestLevelUp()
{
	MapClass & map = MapClass::Instance;
	Clean();
	Grid(15);
	Raise(6, 6, 30);
	world.At(6, 6).Level = 1;
	world.At(6, 6).FoggedObjects = new DynamicVectorClass<FoggedObjectClass *>;
	world.At(7, 6).FoggedObjects = new DynamicVectorClass<FoggedObjectClass *>;
	map.LowestLevel = 4;
	CellStruct const order[4] = {{6, 6}, {7, 6}, {6, 7}, {7, 7}};
	RectangleStruct before[4];
	for (int i = 0; i < 4; ++i) {
		before[i] = Rect(order[i].X, order[i].Y);
	}

	Check("level up: true (the flag not read)", RMG::ApplyCornersAround(true, CellStruct{6, 6}));
	Check("level up: four ramps at level 1",
		Shaped(6, 6, 1, 5) && Shaped(7, 6, 1, 6) && Shaped(6, 7, 1, 8) && Shaped(7, 7, 1, 7));
	Check("level up: (6, 6) kept its level and its fogged objects; (7, 6) did not",
		world.At(6, 6).FoggedObjects != nullptr && world.At(7, 6).FoggedObjects == nullptr);
	Check("level up: the lowest level 1", map.LowestLevel == 1);
	Check("level up: the cells around flat", Untouched(5, 5) && Untouched(8, 7) && Untouched(7, 8));
	Joined joined;
	for (int i = 0; i < 4; ++i) {
		RectangleStruct const after = Rect(order[i].X, order[i].Y);
		joined.Add(before[i], &after);
	}
	Check("level up: one redraw rectangle", W10a::World::DirtyCount() == 1);
	if (W10a::World::DirtyCount() >= 1) {
		Check("level up: the cells' rectangle", Same(W10a::World::Dirty(0), joined.Shown()));
	}
}

// A corner 16 above the rest: no cell is within a level; nothing changes
// but the grid freed and an empty rectangle redrawn (the box not walked).
void TestTooSteep()
{
	MapClass & map = MapClass::Instance;
	Clean();
	Grid(0);
	Raise(6, 6, 16);
	Mover unit(AbstractType::Unit, &world.At(6, 6), 50);
	world.At(6, 6).FirstObject = &unit;
	world.At(8, 8).SlopeIndex = 9;
	world.At(8, 8).IsoTileTypeIndex = Tile(7);
	map.LowestLevel = 4;

	Check("too steep: true", RMG::ApplyCornersAround(false, CellStruct{6, 6}));
	Check("too steep: the grid freed", RMG::Corners == nullptr);
	Check("too steep: nothing reshaped", Untouched(6, 6) && Untouched(7, 6) && Untouched(6, 7) && Untouched(7, 7));
	Check("too steep: no object marked", Events.empty());
	Check("too steep: no radar cell, the lowest level kept", W10a::World::RadarCount() == 0 && map.LowestLevel == 4);
	Check("too steep: the box not walked", world.At(8, 8).IsoTileTypeIndex == Tile(7));
	Check("too steep: one redraw rectangle", W10a::World::DirtyCount() == 1);
	if (W10a::World::DirtyCount() >= 1) {
		Check("too steep: the empty rectangle, Y moved", Same(W10a::World::Dirty(0), RectangleStruct{0, -7, 0, 0}));
	}
	world.At(6, 6).FirstObject = nullptr;
}

// A corner 7 above the rest: within a level but no slope matches; the
// level is set, the tile and slope are not, the old rectangles only.
void TestNoMatch()
{
	Clean();
	Grid(0);
	Raise(6, 6, 7);
	CellClass & cell = world.At(6, 6);
	cell.Level = 1;
	cell.IsoTileTypeIndex = Tile(0);
	Mover unit(AbstractType::Unit, &cell, 60);
	cell.FirstObject = &unit;
	CellStruct const order[4] = {{6, 6}, {7, 6}, {6, 7}, {7, 7}};
	Joined joined;
	for (CellStruct const at : order) {
		joined.Add(Rect(at.X, at.Y), nullptr);
	}

	Check("no match: true", RMG::ApplyCornersAround(false, CellStruct{6, 6}));
	Check("no match: (6, 6) at level 0, its tile kept",
		cell.Level == 0 && cell.IsoTileTypeIndex == Tile(0) && cell.SlopeIndex == 0);
	Check("no match: the others without a tile", Untouched(7, 6) && Untouched(6, 7) && Untouched(7, 7));
	Check("no match: the object up and down", Joined_Events(Events) == "up 60 L1\ndown 60 L0\nheight 60 0 L0\n");
	Check("no match: the radar told once each", W10a::World::RadarCount() == 4 && W10a::World::RadarHas(7, 7));
	Check("no match: one redraw rectangle", W10a::World::DirtyCount() == 1);
	if (W10a::World::DirtyCount() >= 1) {
		Check("no match: the old rectangles", Same(W10a::World::Dirty(0), joined.Shown()));
	}
	cell.FirstObject = nullptr;
}

// The window's ends: the cell's coordinates are grid indices (quirk), 14
// each way, held to 0 and to Right - Left.
void TestWindow()
{
	Clean();
	Grid(0);
	Raise(6, 6, 15);
	// (20, 20): grid 6 .. 13, so only (7, 7) (grid (6, 6)); a window of
	// cells round (20, 20) would take grid 5 and (6, 6) too.
	Check("window from 6: true", RMG::ApplyCornersAround(false, CellStruct{20, 20}));
	Check("window from 6: (7, 7) only",
		Shaped(7, 7, 0, 7) && Untouched(6, 6) && Untouched(7, 6) && Untouched(6, 7) && W10a::World::RadarCount() == 1);

	Clean();
	Grid(0);
	Raise(6, 6, 15);
	// (-9, -9): grid 0 .. 5, so only (6, 6) (grid (5, 5)).
	Check("window to 5: true", RMG::ApplyCornersAround(false, CellStruct{-9, -9}));
	Check("window to 5: (6, 6) only",
		Shaped(6, 6, 0, 5) && Untouched(7, 7) && Untouched(7, 6) && Untouched(6, 7) && W10a::World::RadarCount() == 1);
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World theWorld;
	worldPointer = &theWorld;
	MakeTypes();
	MapClass & map = MapClass::Instance;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	int const savedLowest = map.LowestLevel;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	int const savedRamp = IsometricTileTypeClass::RampBase;
	RectangleStruct const savedView = DSurface::ViewBounds;
	map.MapCoordBounds = LTRBStruct{1, 1, 14, 14};
	IsometricTileTypeClass::ClearTile = 1;
	IsometricTileTypeClass::RampBase = 2;
	DSurface::ViewBounds = RectangleStruct{2000, 7, 640, 400};
	{
		W10a::LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, types->TileItems, 24);
		W10a::LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, types->SmudgeItems, 2);
		TestRaisedCorner();
		TestLevelUp();
		TestTooSteep();
		TestNoMatch();
		TestWindow();
		Clean();
	}
	DSurface::ViewBounds = savedView;
	IsometricTileTypeClass::ClearTile = savedClear;
	IsometricTileTypeClass::RampBase = savedRamp;
	map.LowestLevel = savedLowest;
	map.MapCoordBounds = savedBounds;

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w26c13_rmgapply: all passed\n");
	return 0;
}
