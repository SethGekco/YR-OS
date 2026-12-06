// Wave 27 batch 26: TacticalClass::DrawTileExtrasClamped (0x6D8260), the
// tiles' extra pictures (cliff shadows) of an area drawn from the cell
// under its corner, the lepton point first moved onto the map's edges.
// On the wave 10a world (tests/w10a_world.h), as tests/w19g_tilepasses_
// test.cpp runs DrawTileExtrasIn: the view {0, 20, 640, 400} at
// TacticalPos {-320, 0}; the map's MapRect {0, 0, 4, 11}.
//
// Expected values by hand from the disassembly, the walks from a small
// Python model (/tmp/w27b26_py/walk.py at the time; its lines are below):
// the pixel plus TacticalPos less the view's corner through the
// IsoTransformMatrix rows (4.2666683, 8.5333366) and (-4.2666683,
// 8.5333366) in floats, each truncated; Y below 0 moves into X (X -= Y,
// Y = 0), then X below 0 into Y; the cell under it (leptons / 256, both
// not negative now) less 2 in X, plus 3 in Y is the origin; Height / 15 +
// 20 rows, Width / 60 + 7 columns; row r from (origin.X + r / 2, origin.Y
// + (r + 1) / 2), each column one right and one up; the cells
// MapClass::CoordinatesLegal takes (4 < x + y, |x - y| < 4, x + y <= 26).
// The model gives DrawTileExtrasIn's 59 cells for the area w19g calls
// First, which has no clamp. The first argument is not read (a null one
// here).
//
// The cells drawn are seen as in w19g: each cell shows a tile of its own
// with two variants, so DrawTileExtra asks it for its picture
// (GetCellFlag4), which notes the cell. The point and the clip each cell is
// handed are seen through the cliff shadow DrawTileExtra draws for a
// ShadowCaster tile (its own arithmetic pinned by tests/w19l_tiledraw_
// test.cpp): tile 7 of the first slope set (from tile 3), cell 6, frame 12
// at (48, 12), read back by tests/w12u_shapespy.h. A cell (x, y) of level 0
// handed the point P draws its shadow at P + (48 + 30, 12 + 15) + the
// view's corner, kept only inside the clip; the point should be the
// cell's corner on the screen less TacticalPos, 30 left: (30 (x - y) +
// 290, 15 (x + y)).
// VERIFIES 0x6D8260
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

using Cells = std::vector<std::pair<int, int>>;
Cells walked;

// A tile that notes the cell it stands for when its picture is asked for.
class WatchedTile : public IsometricTileTypeClass
{
public:
	SHPStruct * GetImage() const override
	{
		walked.emplace_back(CellX, CellY);
		return nullptr;
	}
	int CellX = 0;
	int CellY = 0;
};

// For the length of a scope every cell shows a watched tile of its own.
struct WatchCells
{
	WatchCells() : Tiles(World::Side * World::Side), Items(World::Side * World::Side)
	{
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				std::size_t const index = static_cast<std::size_t>(y * World::Side + x);
				Tiles[index].CellX = x;
				Tiles[index].CellY = y;
				Tiles[index].VariantCount = 2;
				Items[index] = &Tiles[index];
				world->At(x, y).IsoTileTypeIndex = static_cast<int>(index);
			}
		}
		Lent = std::make_unique<LentArray<IsometricTileTypeClass *>>(IsometricTileTypeClass::Array, Items.data(),
			static_cast<int>(Items.size()));
	}
	~WatchCells()
	{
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
};

void Show(Cells const & cells)
{
	for (auto const & [x, y] : cells) {
		std::printf(" (%d, %d)", x, y);
	}
	std::printf("\n");
}

void Check_Walk(char const * what, RectangleStruct const & area, Cells const & expected)
{
	walked.clear();
	world->Tactical.DrawTileExtrasClamped(nullptr, &area);
	if (walked != expected) {
		Check(what, false);
		std::printf("  got %zu:", walked.size());
		Show(walked);
		std::printf("  expected %zu:", expected.size());
		Show(expected);
	}
}

// The model's walk of the rows `rows` long from origin (ox, oy), `columns`
// cells each, the legal ones (as the model writes them out).
Cells Walk(int ox, int oy, int rows, int columns)
{
	Cells out;
	for (int r = 0; r < rows; ++r) {
		int x = ox + r / 2;
		int y = oy + (r + 1) / 2;
		for (int c = 0; c < columns; ++c) {
			if (4 < x + y && x - y < 4 && y - x < 4 && x + y <= 26) {
				out.emplace_back(x, y);
			}
			++x;
			--y;
		}
	}
	return out;
}

void Test_Walks()
{
	WatchCells watch;
	// First of w19g, {282, 160, 28, 20}: (1032, 1356), no clamp, cell (4,
	// 5), origin (2, 8); 21 rows of 7: the 59 cells DrawTileExtrasIn
	// draws there, (4, 6), (5, 5), (6, 4) first, (14, 12) last.
	Cells const first = Walk(2, 8, 21, 7);
	Check("first: the model's 59, from (4, 6) to (14, 12)", first.size() == 59 && first[0] == std::make_pair(4, 6)
		&& first[1] == std::make_pair(5, 5) && first[2] == std::make_pair(6, 4) && first.back() == std::make_pair(14, 12));
	Check_Walk("first: as DrawTileExtrasIn", RectangleStruct{282, 160, 28, 20}, first);

	// The whole view: (-1365, 1365); X below 0: (0, 2730), cell (0, 10),
	// origin (-2, 13); 46 rows of 17: 56 cells, (4, 7) to (14, 12)
	// (DrawTileExtrasIn, unclamped: 77 from (1, 4)).
	Cells const view = Walk(-2, 13, 46, 17);
	Check("view: the model's 56", view.size() == 56 && view[0] == std::make_pair(4, 7)
		&& view.back() == std::make_pair(14, 12));
	Check_Walk("view: clamped in X", RectangleStruct{0, 20, 640, 400}, view);

	// {600, 20, 40, 100}: (1194, -1194); Y below 0: (2388, 0), cell (9,
	// 0), origin (7, 3); 26 rows of 7: only each row's first cell is legal
	// from row 1: (7, 4), (8, 5) ... (14, 11), 8 cells.
	Cells const right = Walk(7, 3, 26, 7);
	Check("right: the model's 8", right == Cells{{7, 4}, {8, 5}, {9, 6}, {10, 7}, {11, 8}, {12, 9}, {13, 10}, {14, 11}});
	Check_Walk("right: clamped in Y", RectangleStruct{600, 20, 40, 100}, right);

	// {243, -413, 0, 0}: (-4023, -3366); Y below 0: (-657, 0); X below 0
	// then: (0, 657), cell (0, 2), origin (-2, 5); 20 rows of 7: 63 cells,
	// (1, 4), (2, 3), (3, 2) ... (12, 10) (an origin one off either way
	// gives 60 or 67).
	Cells const both = Walk(-2, 5, 20, 7);
	Check("both: the model's 63", both.size() == 63 && both[0] == std::make_pair(1, 4)
		&& both[2] == std::make_pair(3, 2) && both.back() == std::make_pair(12, 10));
	Check_Walk("both: clamped in Y, then X", RectangleStruct{243, -413, 0, 0}, both);

	// No area: 20 rows of 7 from the clamped corner all the same.
	Check_Walk("no size: 20 rows of 7", RectangleStruct{282, 160, 0, 0}, Walk(2, 8, 20, 7));
}

// --- the points and the clip ---------------------------------------------------------------

void Test_Points()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite shadow(4, 2, 15);
	spy.Watch(shadow);
	LightConvertClass * lights[1] = {palette.Get()};
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
	SHPStruct * const savedShape = IsometricTileTypeClass::ShadowShape;
	IsometricTileTypeClass::ShadowShape = shadow.Get();
	int const savedFirst = IsometricTileTypeClass::SlopeSetPieces;
	int const savedSecond = IsometricTileTypeClass::SlopeSetPieces2;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::SlopeSetPieces = 3;
	IsometricTileTypeClass::SlopeSetPieces2 = 100;
	IsometricTileTypeClass::ClearTile = 0;

	// Every place tile 7, a ShadowCaster (the cells left at 0xFFFF draw the
	// clear tile 0, the same type, cell 0: no shadow).
	IsometricTileTypeClass caster;
	caster.ArrayIndex = 7;
	caster.ShadowCaster = true;
	std::vector<IsometricTileTypeClass *> items(8, &caster);
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items.data(), 8);
	struct Kept
	{
		int X;
		int Y;
		int Index;
		unsigned char Sub;
		signed char Level;
	};
	std::vector<Kept> kept;
	auto const show = [&](int x, int y) {
		CellClass & cell = world->At(x, y);
		kept.push_back(Kept{x, y, cell.IsoTileTypeIndex, static_cast<unsigned char>(cell.SubTileIndex),
			static_cast<signed char>(cell.Level)});
		cell.IsoTileTypeIndex = 7;
		cell.SubTileIndex = 6;
		cell.Level = 0;
	};
	// (7, 5) and (8, 6) are walked inside the area {300, 200, 200, 150}
	// (cell (5, 6) under its corner, origin (3, 9), 30 rows of 10); (12,
	// 12) is walked too but its shadow falls below the area (inside the
	// view).
	show(7, 5);
	show(8, 6);
	show(12, 12);
	RectangleStruct const area{300, 200, 200, 150};
	spy.Clear();
	world->Tactical.DrawTileExtrasClamped(nullptr, &area);
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws(Point2D{area.X, area.Y});
	// (7, 5): P (350, 180), the shadow at (350 + 78 - 300, 180 + 27 + 20 -
	// 200) = (128, 27) from the area's corner; (8, 6): P (350, 210), at
	// (128, 57).
	bool at27 = false;
	bool at57 = false;
	for (ShapeSpy::Drawn const & d : draws) {
		at27 = at27 || (d.Where.X == 128 && d.Where.Y == 27 && d.Frame == 12);
		at57 = at57 || (d.Where.X == 128 && d.Where.Y == 57 && d.Frame == 12);
	}
	Check("points: two shadows, inside the area only", draws.size() == 2);
	Check("points: (7, 5) at (128, 27)", at27);
	Check("points: (8, 6) at (128, 57)", at57);

	// The view as the area: (12, 12) (P (290, 360), at (368, 387)) is
	// drawn too; (7, 5) at (428, 207), (8, 6) at (428, 237).
	spy.Clear();
	RectangleStruct const view = DSurface::ViewBounds;
	world->Tactical.DrawTileExtrasClamped(nullptr, &view);
	std::vector<ShapeSpy::Drawn> const all = spy.Draws(Point2D{view.X, view.Y});
	int found = 0;
	for (ShapeSpy::Drawn const & d : all) {
		found += (d.Where.X == 368 && d.Where.Y == 387) || (d.Where.X == 428 && d.Where.Y == 207)
			|| (d.Where.X == 428 && d.Where.Y == 237) ? 1 : 0;
	}
	Check("view: three shadows where they belong", all.size() == 3 && found == 3);

	for (Kept const & k : kept) {
		CellClass & cell = world->At(k.X, k.Y);
		cell.IsoTileTypeIndex = k.Index;
		cell.SubTileIndex = static_cast<char>(k.Sub);
		cell.Level = k.Level;
	}
	IsometricTileTypeClass::ClearTile = savedClear;
	IsometricTileTypeClass::SlopeSetPieces = savedFirst;
	IsometricTileTypeClass::SlopeSetPieces2 = savedSecond;
	IsometricTileTypeClass::ShadowShape = savedShape;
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

	Test_Walks();
	Test_Points();

	Game::hWnd = savedWindow;
	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w27b26_tileextras: all passed\n");
	return 0;
}
