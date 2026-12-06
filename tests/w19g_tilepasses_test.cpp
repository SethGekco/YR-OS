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
//    y) + 290, 15 (x + y) + 20, 60, 30}: the box a tile is drawn in (the
//    cell's corner, as the visible cell's box);
//  - the cells' tile, cliff-shadow and blank-tile drawers (0x480350,
//    0x4802A0, 0x480180) and the tile type's cell picture they draw
//    through (0x547CF0) are real since wave 19b. The tiles and blank tiles
//    are seen on the work surface with tests/w19l_cellprobe.h: every cell
//    of the world has the probe's light and an intensity of its own (8 n +
//    4 for cell n = 16 y + x, so each cell's alpha level differs), so a
//    draw's colour tells the cell; the light tells a tile (the cell's) from
//    a blank tile (the first light). Each draw is noted where it begins:
//    the point a pass handed the cell (x as it is; y plus the view's top,
//    less 15 a level, for a tile; as it is for a blank tile) or the clip's
//    corner where the clip cuts it; a draw the clip leaves nothing of is
//    not drawn at all, and one whose clipped part misses the diamond draws
//    nothing (its colour is not seen; by hand from the diamond's rows, 2
//    |14 - r| to 60 - 2 |14 - r|). The clear tile (ClearTile) is a tile
//    type with a picture of bytes 7. The cliff-shadow pass is seen through
//    the tiles: while it runs each cell shows a tile of its own whose chain
//    has two tiles, so DrawTileExtra asks it for its picture
//    (GetCellFlag4), which notes the cell; the points and clips that pass
//    is given are not seen any more (DrawTileExtra's own arithmetic is
//    verified in tests/w19l_tiledraw_test.cpp). The fogged objects'
//    drawing (0x4D1890, real since wave 19a) is seen through
//    tests/w19a_fogprobe.h, which records the area of each run.
// VERIFIES 0x6D7560
// VERIFIES 0x6D7C00
// VERIFIES 0x6D7F20
// VERIFIES 0x6D2DE0
// VERIFIES 0x6D3040
// VERIFIES 0x6D3470
// VERIFIES 0x6D2B60
#include "w10a_world.h"
#include "w19a_fogprobe.h"
#include "w19l_cellprobe.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "tactical/tacticalclass.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
CellProbe::Canvas * canvas = nullptr;

// A draw read back: the cell its colour tells (-1 when it drew nothing),
// the light's mark (1 the cells', 2 the first), the picture's byte, where
// it began. The cliff-shadow pass's notes use the cell alone.
struct Drawn
{
	int X;
	int Y;
	int Light;
	int Byte;
	Point2D Lock;
};
std::vector<Drawn> tiles;
std::vector<Drawn> pictureExtras;
std::vector<Drawn> blanks;
std::vector<Drawn> extras;
std::vector<RectangleStruct> fogged;

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The cell's own intensity, and the cell of each alpha level (the levels
// of cells 249 on are not told apart; no pass here draws them).
int Intensity(int x, int y)
{
	return 8 * (y * World::Side + x) + 4;
}
int cellOfLevel[256];
void MakeLevels()
{
	std::fill(std::begin(cellOfLevel), std::end(cellOfLevel), -1);
	for (int n = 0; n < 249; ++n) {
		cellOfLevel[CellProbe::LevelOf(8 * n + 4)] = n;
	}
}

// The canvas's draws sorted out: tiles, the extra pictures of tiles (bytes
// 0xF) and blank tiles.
void Collect()
{
	for (CellProbe::Draw const & draw : canvas->Draws) {
		Drawn drawn{-1, -1, 0, 0, Point2D{draw.X, draw.Y}};
		if (draw.Mark != CellProbe::Empty) {
			int const n = cellOfLevel[draw.Mark >> 8];
			if (n >= 0) {
				drawn.X = n % World::Side;
				drawn.Y = n / World::Side;
			}
			drawn.Light = (draw.Mark >> 4) & 0xF;
			drawn.Byte = draw.Mark & 0xF;
		}
		if (drawn.Byte == 0xF) {
			pictureExtras.push_back(drawn);
		} else if (drawn.Light == 2) {
			blanks.push_back(drawn);
		} else {
			tiles.push_back(drawn);
		}
	}
	canvas->Draws.clear();
}

// Cell (x, y)'s tile through its light, handed the point (atX, atY) and
// `clip`: begun at the point (y plus the view's top, less 15 a level) or
// the clip's corner.
bool Is(Drawn const & drawn, int x, int y, int atX, int atY, RectangleStruct const * clip)
{
	int const top = atY + DSurface::ViewBounds.Y - 15 * world->At(x, y).Level;
	return drawn.X == x && drawn.Y == y && drawn.Light == 1 && drawn.Lock.X == std::max(atX, clip->X)
		&& drawn.Lock.Y == std::max(top, clip->Y);
}

// A draw at (x, y) that drew nothing (the clip's part misses the diamond).
bool IsBlind(Drawn const & drawn, int x, int y)
{
	return drawn.X == -1 && drawn.Lock.X == x && drawn.Lock.Y == y;
}

// The tile type the clear tile is: one cell, a picture of bytes 7.
CellProbe::Picture clearPicture(1, 7);
IsometricTileTypeClass clearType;

// A tile that notes the cell it stands for when its picture is asked for.
class WatchedTile : public IsometricTileTypeClass
{
public:
	SHPStruct * GetImage() const override
	{
		extras.push_back(Drawn{CellX, CellY, 0, 0, Point2D{0, 0}});
		return nullptr;
	}
	int CellX = 0;
	int CellY = 0;
};

// For the length of a scope every cell of the world shows a watched tile
// of its own (index y * 16 + x; a chain of two tiles), after the clear
// tile at 256.
struct WatchExtras
{
	WatchExtras() : Tiles(World::Side * World::Side), Items(World::Side * World::Side + 1)
	{
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				int const index = y * World::Side + x;
				Tiles[static_cast<std::size_t>(index)].CellX = x;
				Tiles[static_cast<std::size_t>(index)].CellY = y;
				Tiles[static_cast<std::size_t>(index)].VariantCount = 2;
				Items[static_cast<std::size_t>(index)] = &Tiles[static_cast<std::size_t>(index)];
				world->At(x, y).IsoTileTypeIndex = index;
			}
		}
		Items.back() = &clearType;
		Lent = std::make_unique<LentArray<IsometricTileTypeClass *>>(IsometricTileTypeClass::Array, Items.data(),
			static_cast<int>(Items.size()));
		SavedClear = IsometricTileTypeClass::ClearTile;
		IsometricTileTypeClass::ClearTile = World::Side * World::Side;
	}
	~WatchExtras()
	{
		IsometricTileTypeClass::ClearTile = SavedClear;
		Lent.reset();
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world->At(x, y).IsoTileTypeIndex = 0xFFFF;
			}
		}
	}
	std::vector<WatchedTile> Tiles;
	std::vector<IsometricTileTypeClass *> Items;
	std::unique_ptr<LentArray<IsometricTileTypeClass *>> Lent;
	int SavedClear = 0;
};

// The cell drawn is (x, y) in the order of the pass (the extras record
// no point or clip).
bool IsAt(Drawn const & drawn, int x, int y)
{
	return drawn.X == x && drawn.Y == y;
}

// The point of cell (x, y) as the tile passes draw it.
bool IsCell(Drawn const & drawn, int x, int y, RectangleStruct const * clip)
{
	return Is(drawn, x, y, 30 * (x - y) + 290, 15 * (x + y), clip);
}

void Forget()
{
	canvas->Draws.clear();
	tiles.clear();
	pictureExtras.clear();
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
	// cells whose tile rectangles meet it (x - y from -2 to 0, x + y from
	// 8 to 10): (3, 5) and (4, 4) (row 1), (4, 5) (row 2), (4, 6) and
	// (5, 5) (row 3). The clip's corner cuts (3, 5) and (4, 6) at their
	// left.
	Forget();
	RectangleStruct const clip{250, 130, 500, 500};
	tactical.DrawTilesIn(&First, &clip);
	Collect();
	Check("tiles in: five cells", tiles.size() == 5);
	if (tiles.size() == 5) {
		Check("tiles in: (3, 5)", IsCell(tiles[0], 3, 5, &clip) && tiles[0].Lock.X == 250);
		Check("tiles in: (4, 4)", IsCell(tiles[1], 4, 4, &clip));
		Check("tiles in: (4, 5)", IsCell(tiles[2], 4, 5, &clip));
		Check("tiles in: (4, 6)", IsCell(tiles[3], 4, 6, &clip) && tiles[3].Lock.X == 250);
		Check("tiles in: (5, 5)", IsCell(tiles[4], 5, 5, &clip));
		Check("tiles in: the clear tile's picture", tiles[0].Byte == 7 && tiles[4].Byte == 7);
	}

	// The whole view: corner (-320, 0), leptons (-1365, 1365): toward zero
	// cell (-5, 5) (no lower bound); 43 rows of 14 from (-7, 5): every
	// legal cell, 77 (x + y from 5 to 26: 11 rows of 4 and 11 of 3), from
	// (1, 4) to (14, 12), every one within the view.
	Forget();
	tactical.DrawTilesIn(&DSurface::ViewBounds, &DSurface::ViewBounds);
	Collect();
	Check("tiles in the view: 77 cells", tiles.size() == 77);
	if (tiles.size() == 77) {
		Check("tiles in the view: first (1, 4), (2, 3)", IsCell(tiles[0], 1, 4, &DSurface::ViewBounds)
			&& IsCell(tiles[1], 2, 3, &DSurface::ViewBounds));
		Check("tiles in the view: last (14, 12)", IsCell(tiles[76], 14, 12, &DSurface::ViewBounds));
	}

	// A cell whose tile rectangle is empty is passed over: a tile without
	// a picture at (4, 4) (GetTileRect: its corner, 0 by 0).
	static IsometricTileTypeClass tileType;
	tileType.Image = nullptr;
	IsometricTileTypeClass * items[2] = {&tileType, &clearType};
	{
		LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 2);
		IsometricTileTypeClass::ClearTile = 1;
		world->At(4, 4).IsoTileTypeIndex = 0;
		Forget();
		tactical.DrawTilesIn(&First, &clip);
		Collect();
		world->At(4, 4).IsoTileTypeIndex = 0xFFFF;
		IsometricTileTypeClass::ClearTile = 0;
	}
	Check("tiles in: an empty tile rectangle passed over", tiles.size() == 4 && IsCell(tiles[0], 3, 5, &clip)
		&& IsCell(tiles[1], 4, 5, &clip) && IsCell(tiles[2], 4, 6, &clip) && IsCell(tiles[3], 5, 5, &clip));
}

void TestExtrasIn()
{
	TacticalClass & tactical = world->Tactical;
	// The same corner cell (4, 5), asked of the map; 21 rows of 7 from (2,
	// 8): 59 legal cells, from (4, 6), (5, 5), (6, 4) to (14, 12), with
	// no test of the tile rectangle.
	WatchExtras watch;
	Forget();
	RectangleStruct const clip{1, 2, 3, 4};
	tactical.DrawTileExtrasIn(&First, &clip);
	Check("extras in: 59 cells", extras.size() == 59);
	if (extras.size() == 59) {
		Check("extras in: (4, 6), (5, 5), (6, 4) first", IsAt(extras[0], 4, 6) && IsAt(extras[1], 5, 5)
			&& IsAt(extras[2], 6, 4));
		Check("extras in: (14, 12) last", IsAt(extras[58], 14, 12));
	}
	// The whole view: the map's cell under (-1365, 1365) is (-6, 5) (its
	// division rounds down), the walk from (-8, 8), 46 rows of 17: 77
	// cells, from (1, 4) to (14, 12).
	Forget();
	tactical.DrawTileExtrasIn(&DSurface::ViewBounds, &DSurface::ViewBounds);
	Check("extras in the view: 77 cells", extras.size() == 77);
	if (extras.size() == 77) {
		Check("extras in the view: first (1, 4)", IsAt(extras[0], 1, 4));
		Check("extras in the view: last (14, 12)", IsAt(extras[76], 14, 12));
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
	Collect();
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
	// (6, 5) at level 0 with a tile whose picture has its extra part
	// (bytes 3; its extra picture, bytes 0xF, four rows above).
	static IsometricTileTypeClass tileType;
	CellProbe::Picture picture(1, 3, true);
	tileType.Image = picture.AsImage();
	tileType.VariantCount = 1;
	IsometricTileTypeClass * items[2] = {&tileType, &clearType};
	{
		LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 2);
		IsometricTileTypeClass::ClearTile = 1;
		world->At(6, 5).IsoTileTypeIndex = 0;
		Forget();
		tactical.DrawTilesAround(&cell, &box);
		Collect();
		world->At(6, 5).IsoTileTypeIndex = 0xFFFF;
		IsometricTileTypeClass::ClearTile = 0;
	}
	// Step 0 (base (5, 5)): (5, 6), (6, 6), (6, 5); step 2 (base (6, 6)):
	// (6, 7) and (7, 7) at level 0 no, (7, 6) yes; step 4 (base (7, 7)):
	// (8, 8).
	Check("around: five tiles", tiles.size() == 5);
	if (tiles.size() == 5) {
		Check("around: (5, 6)", Is(tiles[0], 5, 6, 260, 165, &DSurface::ViewBounds));
		Check("around: (6, 6)", Is(tiles[1], 6, 6, 290, 180, &DSurface::ViewBounds));
		Check("around: (6, 5) with its extra picture", Is(tiles[2], 6, 5, 320, 165, &DSurface::ViewBounds)
			&& tiles[2].Byte == 3 && pictureExtras.size() == 1 && IsAt(pictureExtras[0], 6, 5)
			&& pictureExtras[0].Lock.X == 320 && pictureExtras[0].Lock.Y == 181);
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
	Collect();
	Check("around: tall pictures", tiles.size() == 3 && Is(tiles[0], 5, 5, 290, 150, &DSurface::ViewBounds)
		&& Is(tiles[1], 6, 7, 260, 195, &DSurface::ViewBounds) && Is(tiles[2], 7, 7, 290, 210, &DSurface::ViewBounds));
	world->At(6, 7).Level = 0;
	world->At(6, 7).unknown_11D = 0;
	world->At(7, 7).unknown_11D = 0;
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

	// Tiles, not whole: the first area (5 cells), the second (3: (6, 4),
	// (6, 5), (7, 5)), the visible cell (5, 5) by itself (its box {290,
	// 170, 60, 30} meets the view), the dirty area {300, 170, 20, 20}
	// (moved down 20): (4, 5), (5, 5), (5, 6); each area its own clip.
	// Each tile rectangle is the box its tile is drawn in, so all twelve
	// draw; three draw nothing, their part within the area missing the
	// diamond (row r spans columns 2 |14 - r| to 60 - 2 |14 - r|): the
	// first area's (3, 5) (columns 52 to 59 of rows 20 to 29) and (4, 6)
	// (columns 52 to 59 of rows 0 to 9), and the dirty area's (5, 6)
	// (columns 40 to 59 of rows 0 to 4).
	Forget();
	tactical.RedrawTiles(&First, &Second, false);
	Collect();
	Check("redraw tiles: 12 drawn", tiles.size() == 12);
	if (tiles.size() == 12) {
		Check("redraw tiles: the first area", IsBlind(tiles[0], 282, 160) && IsCell(tiles[1], 4, 4, &First)
			&& IsCell(tiles[2], 4, 5, &First) && IsBlind(tiles[3], 282, 170) && IsCell(tiles[4], 5, 5, &First));
		Check("redraw tiles: the second area", IsCell(tiles[5], 6, 4, &Second) && IsCell(tiles[6], 6, 5, &Second)
			&& IsCell(tiles[7], 7, 5, &Second));
		Check("redraw tiles: the visible cell", Is(tiles[8], 5, 5, 290, 150, &DSurface::ViewBounds));
		RectangleStruct const dirtyClip{300, 170, 20, 20};
		Check("redraw tiles: the dirty area", IsCell(tiles[9], 4, 5, &dirtyClip) && IsCell(tiles[10], 5, 5, &dirtyClip)
			&& IsBlind(tiles[11], 300, 185));
	}
	// Empty areas are passed over; whole: the view alone.
	Forget();
	tactical.RedrawTiles(&None, &None, true);
	Collect();
	Check("redraw tiles whole: the view's 77", tiles.size() == 77 && IsCell(tiles[0], 1, 4, &DSurface::ViewBounds));

	// Extras, not whole: 59 + 52 for the areas, 59 for the visible cell's
	// box cut by the view, 59 for the dirty area (each walk starts as
	// DrawTileExtrasIn's for that corner: the first area's at (4, 6)).
	{
		WatchExtras watch;
		Forget();
		tactical.RedrawTileExtras(&First, &Second, false);
		Check("redraw extras: 229", extras.size() == 229);
		if (extras.size() == 229) {
			Check("redraw extras: the first area's walk first", IsAt(extras[0], 4, 6) && IsAt(extras[58], 14, 12));
		}
		// Whole: the view (77), the dirty areas all the same (59).
		Forget();
		tactical.RedrawTileExtras(&First, &Second, true);
		Check("redraw extras whole: the view and the dirty area", extras.size() == 136 && IsAt(extras[0], 1, 4)
			&& IsAt(extras[76], 14, 12));
	}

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
	// 30 left, 15 up, 20 down: (290, 170), cut at the clip's corner (300,
	// 180): the first tile type (the clear tile's picture) through the
	// first light at the cell's level.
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
	RectangleStruct const clip{300, 180, 100, 100};
	tactical.ClearDirtyAreas(false, 10, -5, &clip);
	Collect();
	Check("clear: the outside area taken out", dirtyAreas.Count == 1);
	Check("clear: the other moved and cut", Same(dirty[0].Rect, RectangleStruct{310, 145, 20, 20}));
	Check("clear: the depth cleared there", word(310, 145) == 0xFFFF && word(329, 164) == 0xFFFF
		&& word(309, 145) == 0 && word(330, 145) == 0 && word(310, 165) == 0);
	Check("clear: the visible cell's blank tile", blanks.size() == 1 && tiles.empty() && IsAt(blanks[0], 5, 5)
		&& blanks[0].Byte == 7 && blanks[0].Lock.X == 300 && blanks[0].Lock.Y == 180);

	// Whole: nothing; without a window no blank tile.
	dirtyAreas.Count = 1;
	Forget();
	tactical.ClearDirtyAreas(true, 10, -5, &clip);
	Collect();
	Check("clear whole: nothing", blanks.empty() && dirtyAreas.Count == 1 && Same(dirty[0].Rect, RectangleStruct{310, 145, 20, 20}));
	void * const window = Game::hWnd;
	Game::hWnd = nullptr;
	Forget();
	tactical.ClearDirtyAreas(false, 0, 0, &clip);
	Collect();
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
	// Every cell the probe's light and its own intensity; the clear tile 0
	// of a lent array with the picture's type; the first light lent.
	CellProbe::Canvas theCanvas;
	canvas = &theCanvas;
	CellProbe::Buffers buffers;
	CellProbe::Light cellLight(&theCanvas, 1);
	CellProbe::Light firstLight(&theCanvas, 2);
	MakeLevels();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			theWorld.At(x, y).Intensity_Terrain = static_cast<unsigned short>(Intensity(x, y));
			theWorld.At(x, y).LightConvert = cellLight.Convert;
		}
	}
	clearType.Image = clearPicture.AsImage();
	clearType.VariantCount = 1;
	IsometricTileTypeClass * clearItems[1] = {&clearType};
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, clearItems, 1);
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 0;
	LightConvertClass * lightItems[1] = {firstLight.Convert};
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lightItems, 1);
	FogProbe::Probe fog([](RectangleStruct const & area) { fogged.push_back(area); });

	TestTilesIn();
	TestExtrasIn();
	TestAround();
	TestPasses();

	IsometricTileTypeClass::ClearTile = savedClear;
	Game::hWnd = savedWindow;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
