// Wave 22b (middle range): the random-map generator's paving checks and
// road-piece search (mapseed/rmgpave), on the wave 20a world (16 x 16
// cells, the grid of records 16 a row; tests/w20r_common.h). The tile sets
// are moved where the fillers of the lent tile array are: pavement 82
// (16), MiscPaveTile 140 (14), PavedRoads 500, PavedRoadEnds 520, Medians
// 540, RampSmooth out of the way. The map is MapWidth 4 / MapLimit 26 or,
// for the walks across a nine-cell strip, 12 / 28. Expected values by hand
// from the pseudocode and disassembly; the draws from a captured twin of
// the generator's Randomizer.
// VERIFIES 0x5A3A60
// VERIFIES 0x5A6BA0
// VERIFIES 0x5A7E90
// VERIFIES 0x5A7D00
// VERIFIES 0x5A7B40
// VERIFIES 0x5A76E0
// VERIFIES 0x5A7070
// VERIFIES 0x5A6D80
// VERIFIES 0x5A8F00
// VERIFIES 0x5A78D0
#include "w10a_world.h"
#include "w20r_common.h"

#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"

#include <cstdio>

namespace {

using W20r::At;
using W20r::Cell;
using W10a::Check;
using Sets = IsometricTileTypeClass;

struct PaveSets
{
	int Saved[6];
	PaveSets()
	{
		int * const sets[6] = {&Sets::PaveTile, &Sets::MiscPaveTile, &Sets::PavedRoads, &Sets::PavedRoadEnds,
			&Sets::Medians, &Sets::RampSmooth};
		int const values[6] = {82, 140, 500, 520, 540, 3300};
		for (int i = 0; i < 6; ++i) {
			Saved[i] = *sets[i];
			*sets[i] = values[i];
		}
	}
	~PaveSets()
	{
		int * const sets[6] = {&Sets::PaveTile, &Sets::MiscPaveTile, &Sets::PavedRoads, &Sets::PavedRoadEnds,
			&Sets::Medians, &Sets::RampSmooth};
		for (int i = 0; i < 6; ++i) {
			*sets[i] = Saved[i];
		}
	}
};

void ClearCells()
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass * const cell = Cell(x, y);
			cell->IsoTileTypeIndex = 0xFFFF;
			cell->SubTileIndex = 0;
			cell->SlopeIndex = 0;
			cell->FirstObject = nullptr;
		}
	}
}

void SetTile(int x, int y, int tile)
{
	Cell(x, y)->IsoTileTypeIndex = tile;
}

void Map(int width, int limit)
{
	RMG::MapWidth = width;
	RMG::MapLimit = limit;
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestWeights(W20r::Grid & grid)
{
	std::vector<CellClass *> const walked = W20r::WalkedCells();
	RMG::SetCellWeights();
	int set = 0;
	for (int i = 0; i < 16 * 16; ++i) {
		RMGCellDataStruct const & r = grid.Records[i];
		if (r.unknown_28 == 0.005 && r.unknown_20 == 0.001) {
			++set;
		}
	}
	RMGCellDataStruct const & r = grid(8, 8);
	Check("SetCellWeights: (8, 8)", r.unknown_28 == 0.005 && r.unknown_20 == 0.001 && r.unknown_08 == 0.0
		&& r.unknown_30 == 0.0);
	Check("SetCellWeights: every walked cell", !walked.empty() && set == static_cast<int>(walked.size()));
	for (int i = 0; i < 16 * 16; ++i) {
		grid.Records[i].unknown_28 = 0.0;
		grid.Records[i].unknown_20 = 0.0;
	}
}

void TestNoCliffs()
{
	ClearCells();
	CellStruct const centre = At(8, 8);
	Check("NoCliffsNear: none", RMG::NoCliffsNear(&centre));
	// The square runs from 1 to 14 both ways.
	SetTile(14, 8, 100);
	Check("NoCliffsNear: X + 6", !RMG::NoCliffsNear(&centre));
	SetTile(14, 8, 0xFFFF);
	SetTile(15, 8, 139);
	Check("NoCliffsNear: X + 7 is outside", RMG::NoCliffsNear(&centre));
	SetTile(15, 8, 0xFFFF);
	SetTile(8, 1, 120);
	Check("NoCliffsNear: Y - 7", !RMG::NoCliffsNear(&centre));
	SetTile(8, 1, 0xFFFF);
	SetTile(8, 15, 120);
	Check("NoCliffsNear: Y + 7 is outside", RMG::NoCliffsNear(&centre));
	SetTile(8, 15, 0xFFFF);
	SetTile(1, 14, 100);
	Check("NoCliffsNear: the corner", !RMG::NoCliffsNear(&centre));
	SetTile(1, 14, 0xFFFF);
	SetTile(9, 9, 99);
	Check("NoCliffsNear: not a cliff", RMG::NoCliffsNear(&centre));
	ClearCells();
}

void TestClearTile(W20r::RowTile & row)
{
	Map(4, 26);
	ClearCells();
	auto put = [](int x, int y) {
		Cell(x, y)->IsoTileTypeIndex = 55;
		Cell(x, y)->SubTileIndex = 3;
	};
	auto cleared = [](int x, int y) { return Cell(x, y)->IsoTileTypeIndex == 0xFFFF && Cell(x, y)->SubTileIndex == 0; };
	auto kept = [](int x, int y) { return Cell(x, y)->IsoTileTypeIndex == 55 && Cell(x, y)->SubTileIndex == 3; };
	put(5, 4);
	put(6, 4);
	put(7, 4);
	RMG::ClearTile(155, At(5, 4));
	Check("ClearTile: both cells", cleared(5, 4) && cleared(6, 4));
	Check("ClearTile: the next cell kept", kept(7, 4));
	// A cell without a picture is left.
	row.File.Cells[1] = nullptr;
	put(5, 4);
	put(6, 4);
	RMG::ClearTile(155, At(5, 4));
	Check("ClearTile: no picture", cleared(5, 4) && kept(6, 4));
	row.File.Cells[1] = &row.File.Images[1];
	// Outside the map ((1, 2), (2, 2): X + Y at most 4).
	put(1, 2);
	put(2, 2);
	RMG::ClearTile(155, At(1, 2));
	Check("ClearTile: outside", kept(1, 2) && kept(2, 2));
	// No tile file.
	put(5, 4);
	RMG::ClearTile(3, At(5, 4));
	Check("ClearTile: no file", kept(5, 4));
	ClearCells();
}

void TestTileFits(W20r::Grid & grid, W20r::RowTile & row)
{
	Map(4, 26);
	ClearCells();
	CellStruct const at = At(5, 4);
	Check("TileFits: blank", RMG::TileFits(155, at, true, true));
	SetTile(6, 4, 20);
	Check("TileFits: water", !RMG::TileFits(155, at, true, true));
	SetTile(6, 4, 3200);
	Check("TileFits: a ramp", RMG::TileFits(155, at, true, true));
	SetTile(6, 4, 0);
	Check("TileFits: tile 0 is blank", RMG::TileFits(155, at, true, true));
	SetTile(6, 4, 0xFFFF);
	// The slope against the picture's ramp kind.
	Cell(5, 4)->SlopeIndex = 2;
	Check("TileFits: another slope", !RMG::TileFits(155, at, false, false));
	row.File.Images[0].RampKind = 2;
	Check("TileFits: the same slope", RMG::TileFits(155, at, false, false));
	// 0x82 zero extended is not 0x82 sign extended.
	Cell(5, 4)->SlopeIndex = 0x82;
	row.File.Images[0].RampKind = static_cast<signed char>(0x82);
	Check("TileFits: slope 0x82 never matches", !RMG::TileFits(155, at, false, false));
	Cell(5, 4)->SlopeIndex = 0;
	row.File.Images[0].RampKind = 0;
	// Marked cells.
	grid(6, 4).unknown_bool_46 = true;
	Check("TileFits: marked", !RMG::TileFits(155, at, true, true));
	Check("TileFits: marked, not asked", RMG::TileFits(155, at, false, true));
	grid(6, 4).unknown_bool_46 = false;
	// (1, 3) is outside, (2, 3) inside.
	CellStruct const edge = At(1, 3);
	Check("TileFits: partly outside", !RMG::TileFits(155, edge, true, true));
	Check("TileFits: partly outside, allowed", RMG::TileFits(155, edge, true, false));
	// A bad cell without a picture is not looked at.
	row.File.Cells[1] = nullptr;
	SetTile(6, 4, 20);
	Check("TileFits: no picture", RMG::TileFits(155, at, true, true));
	row.File.Cells[1] = &row.File.Images[1];
	Check("TileFits: no file", RMG::TileFits(3, at, true, true));
	ClearCells();
}

void TestIsPaved()
{
	Map(4, 26);
	ClearCells();
	RectangleStruct const rect{6, 5, 2, 2};
	Check("IsPaved: blank", !RMG::IsPaved(&rect));
	SetTile(6, 5, 82);
	SetTile(7, 5, 97);
	SetTile(6, 6, 90);
	SetTile(7, 6, 82);
	Check("IsPaved: pavement", RMG::IsPaved(&rect));
	SetTile(7, 6, 147);
	Check("IsPaved: MiscPaveTile + 7", RMG::IsPaved(&rect));
	SetTile(7, 6, 140);
	Check("IsPaved: MiscPaveTile", RMG::IsPaved(&rect));
	SetTile(7, 6, 148);
	Check("IsPaved: MiscPaveTile + 8", !RMG::IsPaved(&rect));
	SetTile(7, 6, 139);
	Check("IsPaved: below MiscPaveTile", !RMG::IsPaved(&rect));
	SetTile(7, 6, 82);
	int dummy = 0;
	Cell(6, 6)->FirstObject = reinterpret_cast<ObjectClass *>(&dummy);
	Check("IsPaved: something standing", !RMG::IsPaved(&rect));
	Cell(6, 6)->FirstObject = nullptr;
	// A corner outside ((1, 3)).
	for (int y = 3; y < 5; ++y) {
		for (int x = 1; x < 3; ++x) {
			SetTile(x, y, 82);
		}
	}
	RectangleStruct const edge{1, 3, 2, 2};
	Check("IsPaved: a corner outside", !RMG::IsPaved(&edge));
	ClearCells();
}

void TestRoadSquare()
{
	Map(4, 26);
	ClearCells();
	for (int y = 5; y < 8; ++y) {
		for (int x = 6; x < 9; ++x) {
			SetTile(x, y, 500 + (x + y) % 2);
		}
	}
	SetTile(7, 6, 540);
	RectangleStruct const rect{6, 5, 3, 3};
	Check("IsRoadSquare: roads, a median, blank below", RMG::IsRoadSquare(&rect));
	SetTile(7, 6, 502);
	Check("IsRoadSquare: the third road tile", !RMG::IsRoadSquare(&rect));
	SetTile(7, 6, 553);
	Check("IsRoadSquare: the last median", RMG::IsRoadSquare(&rect));
	SetTile(8, 8, 20);
	Check("IsRoadSquare: water below", !RMG::IsRoadSquare(&rect));
	SetTile(8, 8, 140);
	Check("IsRoadSquare: MiscPave below", RMG::IsRoadSquare(&rect));
	SetTile(8, 8, 82);
	Check("IsRoadSquare: pavement below", RMG::IsRoadSquare(&rect));
	// The fourth column is not looked at, but a wider rectangle's corner
	// (9, 5) is outside (X - Y 4).
	RectangleStruct const wide{6, 5, 4, 3};
	Check("IsRoadSquare: a corner outside", !RMG::IsRoadSquare(&wide));
	ClearCells();
}

// The draws a call would make, the Randomizer put back.
int TwinScaled(double scale, unsigned max)
{
	Randomizer const saved = MapSeedRandomizer;
	int const value = MapSeed_DrawScaled(scale, 0.0, max);
	MapSeedRandomizer = saved;
	return value;
}

int TwinIndex(int count)
{
	Randomizer const saved = MapSeedRandomizer;
	int const value = MapSeed_DrawIndex(count);
	MapSeedRandomizer = saved;
	return value;
}

void TestPaveReach()
{
	Map(12, 28);
	ClearCells();
	CellStruct const from = At(8, 8);
	RectangleStruct const all{0, 0, 16, 16};
	CellStruct result{};
	// East to X 15 (the strip at 16 reaches X + Y 29): seven cells, so up
	// to three more back.
	int const back = TwinScaled(9.31322574832319e-10, 3);
	Randomizer before = MapSeedRandomizer;
	Check("PaveReach: the result pointer", RMG::PaveReach(&result, &from, &all, 2) == &result);
	Check("PaveReach: east, drawn back", Is(result, 15 - back, 8));
	Check("PaveReach: east, one draw", W20r::DrewTimes(before, 1));
	// The rectangle's right edge plus one: X 10 the last.
	RectangleStruct const narrow{0, 0, 10, 16};
	before = MapSeedRandomizer;
	RMG::PaveReach(&result, &from, &narrow, 2);
	Check("PaveReach: east to the edge", Is(result, 10, 8));
	Check("PaveReach: two cells, no draw", W20r::DrewTimes(before, 0));
	// A road in the strip stops the walk east (no roads east)...
	SetTile(10, 6, 500);
	RMG::PaveReach(&result, &from, &all, 2);
	Check("PaveReach: a road ahead", Is(result, 9, 8));
	SetTile(10, 6, 0xFFFF);
	// ...but not south.
	SetTile(9, 10, 500);
	RectangleStruct const low{0, 0, 16, 10};
	RMG::PaveReach(&result, &from, &low, 4);
	Check("PaveReach: south over a road", Is(result, 8, 10));
	SetTile(9, 10, 0xFFFF);
	// Water stops it south.
	SetTile(12, 9, 20);
	RMG::PaveReach(&result, &from, &low, 4);
	Check("PaveReach: water ahead", Is(result, 8, 8));
	ClearCells();
}

void TestPaveStart()
{
	Map(12, 28);
	ClearCells();
	CellStruct const from = At(8, 8);
	RectangleStruct const all{0, 0, 16, 16};
	CellStruct result{1, 1};
	Check("PaveStart: no pavement", RMG::PaveStart(&result, &from, &all, 2) == &result && Is(result, 0, 0));
	// Pavement at (11, 8): three cells walked, a draw of 0..3 back.
	SetTile(11, 8, 82);
	int const back = TwinIndex(4);
	Randomizer before = MapSeedRandomizer;
	RMG::PaveStart(&result, &from, &all, 2);
	Check("PaveStart: drawn back", Is(result, 11 - back, 8));
	Check("PaveStart: one draw", W20r::DrewTimes(before, 1));
	// A road in the strip at X 11: on to 12, and the strip behind has the
	// road, so no step back whatever the draw.
	SetTile(11, 12, 500);
	before = MapSeedRandomizer;
	RMG::PaveStart(&result, &from, &all, 2);
	Check("PaveStart: past a road", Is(result, 12, 8));
	Check("PaveStart: past a road, one draw", W20r::DrewTimes(before, 1));
	SetTile(11, 12, 0xFFFF);
	// The pavement at the start: no distance, no draw.
	CellStruct const on = At(11, 8);
	before = MapSeedRandomizer;
	RMG::PaveStart(&result, &on, &all, 2);
	Check("PaveStart: from the pavement", Is(result, 11, 8) && W20r::DrewTimes(before, 0));
	// The right edge before the pavement.
	RectangleStruct const narrow{0, 0, 11, 16};
	RMG::PaveStart(&result, &from, &narrow, 2);
	Check("PaveStart: the edge first", Is(result, 0, 0));
	ClearCells();
}

void TestFindRoadPiece()
{
	Map(4, 26);
	ClearCells();
	int saved[109];
	for (int i = 0; i < 109; ++i) {
		saved[i] = RMG::DirtRoadPieces[i].TileIndex;
	}
	CellStruct const cell = At(6, 6);
	int tile = 0;
	CellStruct origin{};
	int joint = 0;

	// One joint, side 0: pieces 95, 96, 97, each its joint (0, 0) north.
	// Tile 156 (one cell with a picture) does not fit on water; the
	// fillers have no file and fit anywhere.
	SetTile(6, 6, 20);
	RMG::DirtRoadPieces[95].TileIndex = 156;
	RMG::DirtRoadPieces[96].TileIndex = 156;
	RMG::DirtRoadPieces[97].TileIndex = 5;
	Randomizer before = MapSeedRandomizer;
	Check("FindRoadPiece: found", RMG::FindRoadPiece(0, cell, 1, &tile, &origin, &joint));
	Check("FindRoadPiece: the piece that fits", tile == 5 && Is(origin, 6, 6) && joint == 0);
	Check("FindRoadPiece: one draw", W20r::DrewTimes(before, 1));
	// None fits.
	RMG::DirtRoadPieces[97].TileIndex = 156;
	before = MapSeedRandomizer;
	Check("FindRoadPiece: none", !RMG::FindRoadPiece(0, cell, 1, &tile, &origin, &joint));
	Check("FindRoadPiece: none, the answers", tile == 0xFFFF && Is(origin, 0, 0) && joint == -1);
	Check("FindRoadPiece: none, one draw", W20r::DrewTimes(before, 1));
	SetTile(6, 6, 0xFFFF);

	// Every piece fits: the drawn place in the list.
	for (int i = 0; i < 109; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = i;
	}
	int const start = TwinIndex(3);
	RMG::FindRoadPiece(0, cell, 1, &tile, &origin, &joint);
	Check("FindRoadPiece: the drawn piece", tile == 95 + start && joint == 0 && Is(origin, 6, 6));
	// Side 4: pieces 92 ((0, 3)), 93 and 94 ((0, 2)); the origin is the
	// cell less the joint.
	int const south = TwinIndex(3);
	RMG::FindRoadPiece(4, At(6, 9), 1, &tile, &origin, &joint);
	Check("FindRoadPiece: side 4", tile == 92 + south && joint == 0 && Is(origin, 6, south == 0 ? 6 : 7));
	// Up to four joints: a piece of two to four whose joint leaves north.
	bool ok = true;
	for (int round = 0; round < 20; ++round) {
		ok = ok && RMG::FindRoadPiece(0, cell, 4, &tile, &origin, &joint);
		RMGRoadPiece const & piece = RMG::DirtRoadPieces[tile];
		ok = ok && piece.Count >= 2 && piece.Count <= 4 && joint >= 0 && joint < piece.Count
			&& piece.Joints[joint].Side == 0 && origin.X == 6 - piece.Joints[joint].Offset.X
			&& origin.Y == 6 - piece.Joints[joint].Offset.Y;
	}
	Check("FindRoadPiece: up to four joints", ok);

	for (int i = 0; i < 109; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = saved[i];
	}
	ClearCells();
}

void TestLayMiscPave(W20r::Grid & grid)
{
	Map(12, 28);
	ClearCells();
	DynamicVectorClass<CellStruct> cells;
	for (int i = 0; i < 50; ++i) {
		cells.AddItem(At(7, 7));
	}
	auto pave = [](int w, int h) {
		for (int y = 7; y < 7 + h; ++y) {
			for (int x = 7; x < 7 + w; ++x) {
				SetTile(x, y, 82);
			}
		}
	};
	pave(6, 4);
	// The twin: the cell, then the tile.
	Randomizer const saved = MapSeedRandomizer;
	MapSeed_DrawIndex(50);
	int const drawn = MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5);
	MapSeedRandomizer = saved;
	int const tile = 148 + drawn;
	Randomizer before = MapSeedRandomizer;
	RMG::LayMiscPave(cells);
	bool laid = true;
	for (int y = 7; y < 11; ++y) {
		for (int x = 7; x < 13; ++x) {
			bool const origin = (x - 7) % 2 == 0 && (y - 7) % 2 == 0;
			laid = laid && Cell(x, y)->IsoTileTypeIndex == (origin ? tile : 82);
		}
	}
	Check("LayMiscPave: 6 x 4, six tiles", laid);
	Check("LayMiscPave: their region", grid(9, 9).MapRegionIndex == -1 && grid(8, 8).MapRegionIndex == 0);
	Check("LayMiscPave: two draws", W20r::DrewTimes(before, 2));

	// 6 x 4 blocked: 4 x 6.
	ClearCells();
	pave(4, 6);
	SetTile(11, 7, 20);
	Randomizer const again = MapSeedRandomizer;
	MapSeed_DrawIndex(50);
	int const second = 148 + MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5);
	MapSeedRandomizer = again;
	RMG::LayMiscPave(cells);
	Check("LayMiscPave: 4 x 6", Cell(7, 11)->IsoTileTypeIndex == second && Cell(9, 11)->IsoTileTypeIndex == second
		&& Cell(9, 7)->IsoTileTypeIndex == second && Cell(8, 11)->IsoTileTypeIndex == 82);

	// Nothing paved: ten tries, a draw each.
	ClearCells();
	before = MapSeedRandomizer;
	RMG::LayMiscPave(cells);
	Check("LayMiscPave: ten tries", W20r::DrewTimes(before, 10));
	// Fewer than 50 cells: nothing to lay.
	cells.RemoveItem(0);
	pave(6, 4);
	before = MapSeedRandomizer;
	RMG::LayMiscPave(cells);
	Check("LayMiscPave: 49 cells", Cell(7, 7)->IsoTileTypeIndex == 82 && W20r::DrewTimes(before, 0));
	ClearCells();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	W20r::Grid grid;
	W20r::TileSets sets;
	PaveSets pave;
	W20r::Tiles tiles;
	W20r::RowTile row(155, 2, 0, 0);
	W20r::RowTile single(156, 1, 0);
	tiles.Put(155, &row.Type);
	tiles.Put(156, &single.Type);
	W20r::RowTile misc[6] = {{148, 1, 0}, {149, 1, 0}, {150, 1, 0}, {151, 1, 0}, {152, 1, 0}, {153, 1, 0}};
	for (int i = 0; i < 6; ++i) {
		tiles.Put(148 + i, &misc[i].Type);
	}
	MapSeedRandomizer = Randomizer(12345);

	TestWeights(grid);
	TestNoCliffs();
	TestClearTile(row);
	TestTileFits(grid, row);
	TestIsPaved();
	TestRoadSquare();
	TestPaveReach();
	TestPaveStart();
	TestFindRoadPiece();
	TestLayMiscPave(grid);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
