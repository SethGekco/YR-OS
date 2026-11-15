// Render's passes of the tiles, their extra pictures, the fogged objects
// and the dirty areas (wave 19g) on the wave 10a world.
//
// Expected values: the cells under an area's corner and the diamond walks
// from a small Python model (the IsoTransformMatrix rows 4.2666683 /
// 8.5333366 in floats, the walk, MapClass::CoordinatesLegal and the
// tile rectangles); the points and rectangles by hand:
//  - the view is {0, 20, 640, 400} at TacticalPos {-320, 0}; a cell (x,
//    y)'s corner is (30 (x - y), 15 (x + y)) on the screen, so the point a
//    tile is drawn at (CoordsToClient, 30 left) is (30 (x - y) + 290, 15
//    (x + y)), and a visible cell's box (as RedrawBuildings has it) is
//    {30 (x - y) + 290, 15 (x + y) + 20, 60, 30};
//  - a cell's tile rectangle (GetTileRect, no tile, level 0) is {30 (x -
//    y) + 290, 15 (x + y) + 35, 60, 30};
//  - the tile, extra-picture and blank-tile drawers are pending seams
//    (0x480350, 0x4802A0, 0x480180) whose handlers record their
//    arguments; the fogged objects' drawing (0x4D1890, real since wave
//    19a) is seen through tests/w19a_fogprobe.h, which records the area of
//    each run.
// VERIFIES 0x6D7560
// VERIFIES 0x6D7C00
// VERIFIES 0x6D7F20
// VERIFIES 0x6D2DE0
// VERIFIES 0x6D3040
// VERIFIES 0x6D3470
// VERIFIES 0x6D2B60
#include "w10a_world.h"
#include "w19a_fogprobe.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

struct Drawn
{
	int X;
	int Y;
	Point2D At;
	RectangleStruct const * Clip;
	RectangleStruct ClipValue;
};
std::vector<Drawn> tiles;
std::vector<Drawn> extras;
std::vector<Drawn> blanks;
std::vector<RectangleStruct> fogged;

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool Is(Drawn const & drawn, int x, int y, int atX, int atY, RectangleStruct const * clip)
{
	return drawn.X == x && drawn.Y == y && drawn.At.X == atX && drawn.At.Y == atY && drawn.Clip == clip;
}

// The point of cell (x, y) as the tile passes draw it.
bool IsCell(Drawn const & drawn, int x, int y, RectangleStruct const * clip)
{
	return Is(drawn, x, y, 30 * (x - y) + 290, 15 * (x + y), clip);
}

void Forget()
{
	tiles.clear();
	extras.clear();
	blanks.clear();
	fogged.clear();
}

RectangleStruct const First{282, 160, 28, 20};
RectangleStruct const Second{350, 190, 20, 20};
RectangleStruct const None{0, 0, 0, 0};

void TestTilesIn()
{
	TacticalClass & tactical = world->Tactical;
	// {282, 160, 28, 20}: corner (-38, 140) on the map's side, (1032,
	// 1356) in leptons, cell (4, 5); 18 rows of 4 from (2, 5). The legal
	// cells whose tile rectangles meet it: (3, 4), then (3, 5) and (4, 4)
	// (row 1), then (4, 5).
	Forget();
	RectangleStruct const clip{1, 2, 3, 4};
	tactical.DrawTilesIn(&First, &clip);
	Check("tiles in: four cells", tiles.size() == 4);
	if (tiles.size() == 4) {
		Check("tiles in: (3, 4)", IsCell(tiles[0], 3, 4, &clip));
		Check("tiles in: (3, 5)", IsCell(tiles[1], 3, 5, &clip));
		Check("tiles in: (4, 4)", IsCell(tiles[2], 4, 4, &clip));
		Check("tiles in: (4, 5)", IsCell(tiles[3], 4, 5, &clip));
	}

	// The whole view: corner (-320, 0), leptons (-1365, 1365): toward zero
	// cell (-5, 5) (no lower bound); 43 rows of 14 from (-7, 5): 74 cells,
	// from (1, 4) to (14, 11).
	Forget();
	tactical.DrawTilesIn(&DSurface::ViewBounds, &DSurface::ViewBounds);
	Check("tiles in the view: 74 cells", tiles.size() == 74);
	if (tiles.size() == 74) {
		Check("tiles in the view: first (1, 4), (2, 3)", IsCell(tiles[0], 1, 4, &DSurface::ViewBounds)
			&& IsCell(tiles[1], 2, 3, &DSurface::ViewBounds));
		Check("tiles in the view: last (14, 11)", IsCell(tiles[73], 14, 11, &DSurface::ViewBounds));
	}

	// A cell whose tile rectangle is empty is passed over: a tile without
	// a picture at (4, 4) (GetTileRect: its centre, 0 by 0).
	static IsometricTileTypeClass tileType;
	tileType.Image = nullptr;
	IsometricTileTypeClass * items[1] = {&tileType};
	{
		LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 1);
		world->At(4, 4).IsoTileTypeIndex = 0;
		Forget();
		tactical.DrawTilesIn(&First, &clip);
		world->At(4, 4).IsoTileTypeIndex = 0xFFFF;
	}
	Check("tiles in: an empty tile rectangle passed over", tiles.size() == 3 && IsCell(tiles[0], 3, 4, &clip)
		&& IsCell(tiles[1], 3, 5, &clip) && IsCell(tiles[2], 4, 5, &clip));
}

void TestExtrasIn()
{
	TacticalClass & tactical = world->Tactical;
	// The same corner cell (4, 5), asked of the map; 21 rows of 7 from (2,
	// 8): 59 legal cells, from (4, 6), (5, 5), (6, 4) to (14, 12), with
	// no test of the tile rectangle.
	Forget();
	RectangleStruct const clip{1, 2, 3, 4};
	tactical.DrawTileExtrasIn(&First, &clip);
	Check("extras in: 59 cells", extras.size() == 59);
	if (extras.size() == 59) {
		Check("extras in: (4, 6), (5, 5), (6, 4) first", IsCell(extras[0], 4, 6, &clip) && IsCell(extras[1], 5, 5, &clip)
			&& IsCell(extras[2], 6, 4, &clip));
		Check("extras in: (14, 12) last", IsCell(extras[58], 14, 12, &clip));
	}
	// The whole view: the map's cell under (-1365, 1365) is (-6, 5) (its
	// division rounds down), the walk from (-8, 8), 46 rows of 17: 77
	// cells, from (1, 4) to (14, 12).
	Forget();
	tactical.DrawTileExtrasIn(&DSurface::ViewBounds, &DSurface::ViewBounds);
	Check("extras in the view: 77 cells", extras.size() == 77);
	if (extras.size() == 77) {
		Check("extras in the view: first (1, 4)", IsCell(extras[0], 1, 4, &DSurface::ViewBounds));
		Check("extras in the view: last (14, 12)", IsCell(extras[76], 14, 12, &DSurface::ViewBounds));
	}
}

void TestAround()
{
	TacticalClass & tactical = world->Tactical;
	RectangleStruct const box{290, 170, 60, 30};
	CellStruct const cell{5, 5};
	// Level 0, its neighbours too, no tiles: the cell's own tile alone, at
	// its corner (0, 150) on the screen less TacticalPos, 30 left: (290,
	// 150), within the view.
	Forget();
	tactical.DrawTilesAround(&cell, &box);
	Check("around: the cell's own tile", tiles.size() == 1 && Is(tiles[0], 5, 5, 290, 150, &DSurface::ViewBounds));

	// Raised: (5, 6) one level up (below, step 0), (6, 6) three up (below
	// right, step 0: one to three above), (7, 6) at level 3 (right of the
	// diagonal at step 2, one above), (8, 8) at level 5 (below right at
	// step 4, one above), each drawn at ProjectLeptons / 256 less
	// TacticalPos, 30 left (AdjustForZ(0) is 0). The cell's own Level 2:
	// its own tile is not drawn.
	world->At(5, 5).Level = 2;
	world->At(5, 6).Level = 1;
	world->At(6, 6).Level = 3;
	world->At(7, 6).Level = 3;
	world->At(8, 8).Level = 5;
	// (6, 5) at level 0 with a tile whose picture has its extra part.
	static IsometricTileTypeClass tileType;
	TileFile file(1);
	file.Images[0].Flags = 1;
	tileType.Image = file.AsImage();
	IsometricTileTypeClass * items[1] = {&tileType};
	{
		LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 1);
		world->At(6, 5).IsoTileTypeIndex = 0;
		Forget();
		tactical.DrawTilesAround(&cell, &box);
		world->At(6, 5).IsoTileTypeIndex = 0xFFFF;
	}
	// Step 0 (base (5, 5)): (5, 6), (6, 6), (6, 5); step 2 (base (6, 6)):
	// (6, 7) and (7, 7) at level 0 no, (7, 6) yes; step 4 (base (7, 7)):
	// (8, 8).
	Check("around: five tiles", tiles.size() == 5);
	if (tiles.size() == 5) {
		Check("around: (5, 6)", Is(tiles[0], 5, 6, 260, 165, &DSurface::ViewBounds));
		Check("around: (6, 6)", Is(tiles[1], 6, 6, 290, 180, &DSurface::ViewBounds));
		Check("around: (6, 5) with its extra picture", Is(tiles[2], 6, 5, 320, 165, &DSurface::ViewBounds));
		Check("around: (7, 6)", Is(tiles[3], 7, 6, 320, 195, &DSurface::ViewBounds));
		Check("around: (8, 8)", Is(tiles[4], 8, 8, 290, 240, &DSurface::ViewBounds));
	}

	// A tall picture (unknown_11D) reaches the step: at step 2 (base (6,
	// 6)) the below neighbour (6, 7) at level 1 with unknown_11D 1 (one
	// below the step: -1 < 0, 1 - 1 >= 0); the middle one (7, 7) at level
	// 0 with 2 (-2 + 1 <= 0, 2 + 1 - 2 > 0). The cell itself at level 0
	// again: its own tile first.
	world->At(5, 5).Level = 0;
	world->At(5, 6).Level = 0;
	world->At(6, 6).Level = 0;
	world->At(7, 6).Level = 0;
	world->At(8, 8).Level = 0;
	world->At(6, 7).Level = 1;
	world->At(6, 7).unknown_11D = 1;
	world->At(7, 7).unknown_11D = 2;
	Forget();
	tactical.DrawTilesAround(&cell, &box);
	world->At(6, 7).Level = 0;
	world->At(6, 7).unknown_11D = 0;
	world->At(7, 7).unknown_11D = 0;
	Check("around: tall pictures", tiles.size() == 3 && Is(tiles[0], 5, 5, 290, 150, &DSurface::ViewBounds)
		&& Is(tiles[1], 6, 7, 260, 195, &DSurface::ViewBounds) && Is(tiles[2], 7, 7, 290, 210, &DSurface::ViewBounds));
}

void TestPasses()
{
	TacticalClass & tactical = world->Tactical;
	tactical.VisibleCells[0] = &world->At(5, 5);
	tactical.VisibleCellCount = 1;
	DynamicVectorClass<DirtyAreaStruct> & dirtyAreas = Drawing::DirtyAreas;
	DirtyAreaStruct * const savedItems = dirtyAreas.Items;
	int const savedCount = dirtyAreas.Count;
	std::vector<DirtyAreaStruct> dirty(1);
	dirty[0].Rect = RectangleStruct{300, 150, 20, 20};
	dirtyAreas.Items = dirty.data();
	dirtyAreas.Count = 1;

	// Tiles, not whole: the first area (4 cells), the second (3: (5, 4),
	// (6, 4), (6, 5)), the visible cell (5, 5) by itself (its box {290,
	// 170, 60, 30} meets the view), the dirty area {300, 170, 20, 20}
	// (moved down 20): (4, 4), (4, 5), (5, 5).
	Forget();
	tactical.RedrawTiles(&First, &Second, false);
	Check("redraw tiles: 11 tiles", tiles.size() == 11);
	if (tiles.size() == 11) {
		Check("redraw tiles: the first area", IsCell(tiles[0], 3, 4, &First) && IsCell(tiles[3], 4, 5, &First));
		Check("redraw tiles: the second area", IsCell(tiles[4], 5, 4, &Second) && IsCell(tiles[5], 6, 4, &Second)
			&& IsCell(tiles[6], 6, 5, &Second));
		Check("redraw tiles: the visible cell", Is(tiles[7], 5, 5, 290, 150, &DSurface::ViewBounds));
		Check("redraw tiles: the dirty area", IsCell(tiles[8], 4, 4, tiles[8].Clip)
			&& Same(tiles[8].ClipValue, RectangleStruct{300, 170, 20, 20}) && IsCell(tiles[9], 4, 5, tiles[9].Clip)
			&& IsCell(tiles[10], 5, 5, tiles[10].Clip));
	}
	// Empty areas are passed over; whole: the view alone.
	Forget();
	tactical.RedrawTiles(&None, &None, true);
	Check("redraw tiles whole: the view's 74", tiles.size() == 74 && tiles[0].Clip == &DSurface::ViewBounds);

	// Extras, not whole: 59 + 52 for the areas, 59 for the visible cell's
	// box cut by the view, 59 for the dirty area.
	Forget();
	tactical.RedrawTileExtras(&First, &Second, false);
	Check("redraw extras: 229", extras.size() == 229);
	if (extras.size() == 229) {
		Check("redraw extras: the areas' clips", extras[0].Clip == &First && extras[59].Clip == &Second);
		Check("redraw extras: the box cut by the view", Same(extras[111].ClipValue, RectangleStruct{290, 170, 60, 30}));
		Check("redraw extras: the dirty area", Same(extras[170].ClipValue, RectangleStruct{300, 170, 20, 20}));
	}
	// Whole: the view (77), the dirty areas all the same (59).
	Forget();
	tactical.RedrawTileExtras(&First, &Second, true);
	Check("redraw extras whole: the view and the dirty area", extras.size() == 136
		&& extras[0].Clip == &DSurface::ViewBounds && Same(extras[77].ClipValue, RectangleStruct{300, 170, 20, 20}));

	// Fogged objects: the areas, the visible cell's box (uncut), the dirty
	// area; whole: the view and the dirty area.
	Forget();
	tactical.RedrawFoggedObjects(&First, &Second, false);
	Check("redraw fogged", fogged.size() == 4 && Same(fogged[0], First) && Same(fogged[1], Second)
		&& Same(fogged[2], RectangleStruct{290, 170, 60, 30}) && Same(fogged[3], RectangleStruct{300, 170, 20, 20}));
	Forget();
	tactical.RedrawFoggedObjects(&First, &None, true);
	Check("redraw fogged whole", fogged.size() == 2 && Same(fogged[0], DSurface::ViewBounds)
		&& Same(fogged[1], RectangleStruct{300, 170, 20, 20}));

	// The dirty areas cleared: moved by (10, -5) and cut to the view's
	// size at (0, 0); [1] {700, 0, 10, 10} falls outside and goes, [0]
	// becomes {310, 145, 20, 20}, the depth buffer cleared there. The
	// visible cell's blank tile at its centre (0, 165) less TacticalPos,
	// 30 left, 15 up, 20 down: (290, 170).
	dirty.resize(2);
	dirty[0].Rect = RectangleStruct{300, 150, 20, 20};
	dirty[1].Rect = RectangleStruct{700, 0, 10, 10};
	dirtyAreas.Items = dirty.data();
	dirtyAreas.Count = 2;
	ZBuffer depth(RectangleStruct{0, 0, 640, 400});
	depth.Fill(0);
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ZBuffer::Instance = &depth;
	auto const word = [&depth](int x, int y) { return *static_cast<unsigned short *>(depth.GetBuffer(x, y)); };
	Forget();
	RectangleStruct const clip{5, 6, 7, 8};
	tactical.ClearDirtyAreas(false, 10, -5, &clip);
	Check("clear: the outside area taken out", dirtyAreas.Count == 1);
	Check("clear: the other moved and cut", Same(dirty[0].Rect, RectangleStruct{310, 145, 20, 20}));
	Check("clear: the depth cleared there", word(310, 145) == 0xFFFF && word(329, 164) == 0xFFFF
		&& word(309, 145) == 0 && word(330, 145) == 0 && word(310, 165) == 0);
	Check("clear: the visible cell's blank tile", blanks.size() == 1 && Is(blanks[0], 5, 5, 290, 170, &clip));

	// Whole: nothing; without a window no blank tile.
	dirtyAreas.Count = 1;
	Forget();
	tactical.ClearDirtyAreas(true, 10, -5, &clip);
	Check("clear whole: nothing", blanks.empty() && dirtyAreas.Count == 1 && Same(dirty[0].Rect, RectangleStruct{310, 145, 20, 20}));
	void * const window = Game::hWnd;
	Game::hWnd = nullptr;
	Forget();
	tactical.ClearDirtyAreas(false, 0, 0, &clip);
	Game::hWnd = window;
	Check("clear without a window: no blank tile", blanks.empty());

	ZBuffer::Instance = savedDepth;
	depth.ReleaseSurface();
	dirtyAreas.Items = savedItems;
	dirtyAreas.Count = savedCount;
	tactical.VisibleCells[0] = nullptr;
	tactical.VisibleCellCount = 0;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-320, 0};
	int windowStandIn = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &windowStandIn;
	auto const note = [](std::vector<Drawn> & into, CellClass * cell, Point2D const * at, RectangleStruct const * clip) {
		into.push_back(Drawn{cell->MapCoords.X, cell->MapCoords.Y, *at, clip, *clip});
	};
	Pending::Handler tile(0x480350, [&](CellClass * cell, Point2D const * at, RectangleStruct const * clip, bool skip) {
		Check("tile: not skipped", !skip);
		note(tiles, cell, at, clip);
	});
	Pending::Handler extra(0x4802A0, [&](CellClass * cell, Point2D const * at, RectangleStruct const * clip) {
		note(extras, cell, at, clip);
	});
	Pending::Handler blank(0x480180, [&](CellClass * cell, Point2D const * at, RectangleStruct const * clip) {
		note(blanks, cell, at, clip);
	});
	FogProbe::Probe fog([](RectangleStruct const & area) { fogged.push_back(area); });

	TestTilesIn();
	TestExtrasIn();
	TestAround();
	TestPasses();

	Game::hWnd = savedWindow;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
