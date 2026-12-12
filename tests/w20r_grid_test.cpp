// VERIFIES 0x579320 (RMG::CliffOffsets initializer)
// VERIFIES 0x57A9C0 (RMG::ShoreOffsets initializer)
// VERIFIES 0x579B70 (RMG::CliffMask)
// VERIFIES 0x579010 (RMG::RaiseCliffGap)
// VERIFIES 0x57B440 (RMG::LayTile)
// VERIFIES 0x579620 (RMG::PlaceCliffPiece)
// VERIFIES 0x578E60 (RMG::BuildCliffs)
// VERIFIES 0x57B210 (RMG::ShoreMask)
// VERIFIES 0x57A430 (RMG::FillShoreGap)
// VERIFIES 0x57A320 (RMG::ClearThinWater)
// VERIFIES 0x57ACF0 (RMG::PlaceShorePiece)
// VERIFIES 0x57A0C0 (RMG::BuildShores)
//
// The random-map generator's cliff and shore passes, wave 20a, on the wave
// 10a world. Expected values by hand from the pseudocode (the masks: bit
// 0x80 the cell at Y - 1, 0x02 at X + 1, 0x08 at Y + 1, 0x20 at X - 1, 0x01,
// 0x04, 0x10, 0x40 the corners clockwise from X + 1, Y - 1); the draws of
// MapSeed_RandomRanged(0, 5) are replayed from a captured twin of the
// generator's Randomizer. Tile sets: water 20, shore pieces 40, cliffs
// 100 (tests/w20r_common.h).
#include "w20r_common.h"

#include <cstdio>
#include <cstdlib>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

MapClass & Map()
{
	return MapClass::Instance;
}

void TestTables()
{
	Check("CliffOffsets: piece 32 one on in X", RMG::CliffOffsets[32].X == 1 && RMG::CliffOffsets[32].Y == 0);
	bool zero = true;
	for (int i = 0; i <= 40; ++i) {
		zero = zero && (i == 32 || (RMG::CliffOffsets[i].X == 0 && RMG::CliffOffsets[i].Y == 0));
	}
	Check("CliffOffsets: the others at the cell", zero);
	Check("ShoreOffsets: 5 and 6", RMG::ShoreOffsets[5].X == 0 && RMG::ShoreOffsets[5].Y == -2
		&& RMG::ShoreOffsets[6].X == -1 && RMG::ShoreOffsets[6].Y == -2);
	Check("ShoreOffsets: 13 and 14", RMG::ShoreOffsets[13].X == -2 && RMG::ShoreOffsets[13].Y == -1
		&& RMG::ShoreOffsets[14].X == -2 && RMG::ShoreOffsets[14].Y == 0);
	Check("ShoreOffsets: 30, 39, 42", RMG::ShoreOffsets[30].X == 0 && RMG::ShoreOffsets[30].Y == 0
		&& RMG::ShoreOffsets[39].Y == -1 && RMG::ShoreOffsets[42].X == 0 && RMG::ShoreOffsets[42].Y == 0);
	Check("ShoreGroups / ShoreDirections: ends", RMG::ShoreGroups[0] == 0 && RMG::ShoreGroups[41] == 25
		&& RMG::ShoreDirections[0] == 4 && RMG::ShoreDirections[22] == 7 && RMG::ShoreDirections[41] == 4);
}

void TestCliffMask(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	Cell(7, 5)->Level = 4;               // X + 1, Y - 1: 0x01
	Cell(5, 5)->Level = 4;               // X - 1, Y - 1: 0x40
	Cell(6, 7)->Level = 4;               // Y + 1, but a cliff
	Cell(6, 7)->IsoTileTypeIndex = 100;
	Cell(5, 6)->Level = 3;               // X - 1, not 4 higher
	CheckIs("CliffMask", RMG::CliffMask(Cell(6, 6)), 0x41);
	grid(6, 6).unknown_bool_4A = false;
	CheckIs("CliffMask: record closed", RMG::CliffMask(Cell(6, 6)), 0);
	CheckIs("CliffMask: off the map", RMG::CliffMask(Cell(2, 2)), 0);
	grid(6, 6).unknown_bool_4A = true;
	world.Reset();

	// A gap: higher cells at Y - 1 and Y + 1 (0x88) raise (6, 6) only.
	Cell(6, 5)->Level = 4;
	Cell(6, 7)->Level = 4;
	Check("RaiseCliffGap: true", RMG::RaiseCliffGap(Cell(6, 6), 5));
	CheckIs("RaiseCliffGap: raised", Cell(6, 6)->Level, 4);
	CheckIs("RaiseCliffGap: the region", grid(6, 6).MapRegionIndex, 5);
	Check("RaiseCliffGap: the neighbours stay", Cell(5, 6)->Level == 0 && Cell(7, 6)->Level == 0
		&& Cell(5, 5)->Level == 0 && Cell(7, 7)->Level == 0 && Cell(6, 5)->Level == 4);
	// Another region's cell: false, nothing raised; region -1 may take it.
	Cell(6, 6)->Level = 0;
	grid(6, 6).MapRegionIndex = 3;
	Check("RaiseCliffGap: another region", !RMG::RaiseCliffGap(Cell(6, 6), 5) && Cell(6, 6)->Level == 0);
	Check("RaiseCliffGap: region -1", RMG::RaiseCliffGap(Cell(6, 6), -1) && Cell(6, 6)->Level == 4
		&& grid(6, 6).MapRegionIndex == -1);
	// No gap: true, nothing changed.
	world.Reset();
	Cell(6, 5)->Level = 4;
	Check("RaiseCliffGap: no gap", RMG::RaiseCliffGap(Cell(6, 6), 5) && Cell(6, 6)->Level == 0);
	world.Reset();
}

void TestCliffPiece(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	W20r::Tiles tiles;
	// Mask 0x82 (higher at Y - 1 and X + 1): piece 39, tile 100 + 38,
	// at the cell; two cells of heights 1 and 2.
	W20r::RowTile piece(138, 2, 1, 2);
	tiles.Put(138, &piece.Type);
	Cell(6, 5)->Level = 4;
	Cell(7, 6)->Level = 4;
	DisplayClass::Instance.SetActiveFoundation(nullptr);
	MapSeedRandomizer = Randomizer(5u);
	Randomizer const before = MapSeedRandomizer;
	Check("PlaceCliffPiece: true", RMG::PlaceCliffPiece(Map(), Cell(6, 6), 0));
	Check("PlaceCliffPiece: one draw", W20r::DrewTimes(before, 1));
	Check("PlaceCliffPiece: the tile being placed", DisplayClass::Instance.CurrentBuildingType == &piece.Type
		&& DisplayClass::Instance.CurrentFoundation_CenterCell.X == 6
		&& DisplayClass::Instance.CurrentFoundation_CenterCell.Y == 6);
	Check("LayTile: first cell", Cell(6, 6)->IsoTileTypeIndex == 138 && Cell(6, 6)->SubTileIndex == 0
		&& Cell(6, 6)->Level == 1);
	Check("LayTile: second cell, height 2 + level 0", Cell(7, 6)->IsoTileTypeIndex == 138
		&& Cell(7, 6)->SubTileIndex == 1 && Cell(7, 6)->Level == 2);

	// A shore tile in the way of a cliff piece: false (the first cell is
	// laid already).
	world.Reset();
	Cell(6, 5)->Level = 4;
	Cell(7, 6)->Level = 4;
	Cell(7, 6)->IsoTileTypeIndex = 43;
	Check("PlaceCliffPiece: a shore cell in the way", !RMG::PlaceCliffPiece(Map(), Cell(6, 6), 0));
	Check("LayTile: the first cell laid, the shore kept", Cell(6, 6)->IsoTileTypeIndex == 138
		&& Cell(7, 6)->IsoTileTypeIndex == 43 && Cell(7, 6)->Level == 4);

	// LayTile with another region's blank cell: the cell joins the region.
	world.Reset();
	grid(6, 6).MapRegionIndex = 2;
	grid(7, 6).MapRegionIndex = 2;
	DisplayClass::Instance.CurrentBuildingType = &piece.Type;
	CellStruct result;
	CellStruct const where = At(6, 6);
	DisplayClass::Instance.SetCursorPos(&result, &where);
	bool ok = true;
	Check("LayTile: another region's blank cells", RMG::LayTile(Map(), 0, 0, 3, 5, &ok, false) && ok);
	Check("LayTile: taken into the region", grid(6, 6).MapRegionIndex == 5 && grid(7, 6).MapRegionIndex == 5
		&& Cell(6, 6)->Level == 4 && Cell(7, 6)->Level == 5);
	// A blank cell of no region with region -1 asked: it takes -1.
	world.Reset();
	grid(6, 6).MapRegionIndex = 0;
	grid(7, 6).MapRegionIndex = 0;
	Cell(7, 6)->IsoTileTypeIndex = 150; // a tile there, region 0, -1 asked: passed over
	ok = true;
	Check("LayTile: region -1, a tiled cell passed over", RMG::LayTile(Map(), 0, 0, 0, -1, &ok, false) && ok);
	Check("LayTile: region -1, the blank cell", grid(6, 6).MapRegionIndex == -1 && Cell(6, 6)->IsoTileTypeIndex == 138
		&& Cell(7, 6)->IsoTileTypeIndex == 150);
	// Not a tile type being placed: false at once.
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	world.Reset();
}

void TestBuildCliffs(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Tiles tiles;
	std::size_t const walked = W20r::WalkedCells().size();
	// The walk is not bounded by the map's height: it runs on until a cell
	// that is not there, so past the 77 cells inside the generator's map it
	// takes the 7 of the last diagonals beyond X + Y = 26 ((12, 15) ..
	// (15, 13); a small Python model of CellIteratorNext over the world).
	CheckIs("the walk visits 84 cells", static_cast<long long>(walked), 84);
	// A flat blank map without a grid: one draw for every flat blank cell,
	// no piece, the grid made and freed.
	DisplayClass::Instance.CurrentBuildingType = &tiles.Filler;
	MapSeedRandomizer = Randomizer(9u);
	Randomizer const before = MapSeedRandomizer;
	Check("BuildCliffs: flat", RMG::BuildCliffs(Map(), 0, 3));
	Check("BuildCliffs: a draw a cell", W20r::DrewTimes(before, static_cast<int>(walked)));
	Check("BuildCliffs: its grid freed", RMG::Cells == nullptr);
	Check("BuildCliffs: placement cleared", DisplayClass::Instance.CurrentBuildingType == nullptr
		&& DisplayClass::Instance.CurrentBuilding == nullptr);

	// A gap, with a grid given: (6, 6) raised into region 7, every record
	// open, the grid kept.
	{
		W20r::Grid grid;
		grid(9, 9).unknown_bool_4A = false;
		Cell(6, 5)->Level = 4;
		Cell(6, 7)->Level = 4;
		Check("BuildCliffs: a gap", RMG::BuildCliffs(Map(), 0, 7));
		Check("BuildCliffs: raised", Cell(6, 6)->Level == 4 && grid(6, 6).MapRegionIndex == 7);
		Check("BuildCliffs: records opened, the grid kept", grid(9, 9).unknown_bool_4A && RMG::Cells == grid.Records);
	}
	world.Reset();
}

void TestShoreMask(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	Cell(6, 5)->IsoTileTypeIndex = 20; // Y - 1: 0x80
	Cell(7, 6)->IsoTileTypeIndex = 25; // X + 1: 0x02
	CheckIs("ShoreMask: mode 0", RMG::ShoreMask(Map(), Cell(6, 6), 0), 0x82);
	CheckIs("ShoreMask: mode 0, a tile", RMG::ShoreMask(Map(), Cell(6, 5), 0), 0);
	CheckIs("ShoreMask: mode 1, water", RMG::ShoreMask(Map(), Cell(6, 5), 1), 0);
	CheckIs("ShoreMask: mode 2, water", RMG::ShoreMask(Map(), Cell(6, 5), 2), 0x04);
	CheckIs("ShoreMask: off the map", RMG::ShoreMask(Map(), Cell(2, 2), 2), 0);
	grid(6, 6).unknown_40 = 0x33;
	CheckIs("ShoreMask: the mask kept", RMG::ShoreMask(Map(), Cell(6, 6), 0), 0x33);
	grid(6, 6).unknown_40 = -1;
	grid(6, 6).unknown_bool_4A = false;
	CheckIs("ShoreMask: record closed", RMG::ShoreMask(Map(), Cell(6, 6), 0), 0);
	grid(6, 6).unknown_bool_4A = true;
	// A missing neighbour counts as the cell's own water.
	Cell(6, 6)->IsoTileTypeIndex = 21;
	CellClass * const saved = Map().Cells.Items[5 * 0x200 + 5];
	Map().Cells.Items[5 * 0x200 + 5] = nullptr;
	CheckIs("ShoreMask: a missing neighbour, the cell wet", RMG::ShoreMask(Map(), Cell(6, 6), 2), 0xC2);
	Map().Cells.Items[5 * 0x200 + 5] = saved;
	world.Reset();
}

void TestShoreGaps(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	// Water at X - 1 and X + 1 (0x22): (6, 6) filled, nothing else.
	Cell(5, 6)->IsoTileTypeIndex = 20;
	Cell(7, 6)->IsoTileTypeIndex = 20;
	{
		W20r::Grid grid;
		Check("FillShoreGap: true", RMG::FillShoreGap(Map(), Cell(6, 6), 5, false));
		Check("FillShoreGap: filled", Cell(6, 6)->IsoTileTypeIndex == 20 && Cell(6, 6)->SubTileIndex == 0
			&& grid(6, 6).MapRegionIndex == 5);
		Check("FillShoreGap: only that cell", Cell(6, 5)->IsoTileTypeIndex == 0xFFFF
			&& Cell(6, 7)->IsoTileTypeIndex == 0xFFFF && Cell(5, 5)->IsoTileTypeIndex == 0xFFFF);
	}
	Cell(6, 6)->IsoTileTypeIndex = 0xFFFF;
	{
		W20r::Grid grid;
		grid(6, 6).MapRegionIndex = 3;
		Check("FillShoreGap: another region", !RMG::FillShoreGap(Map(), Cell(6, 6), 5, false)
			&& Cell(6, 6)->IsoTileTypeIndex == 0xFFFF);
	}
	{
		W20r::Grid grid;
		grid(6, 6).MapRegionIndex = 3;
		Check("FillShoreGap: any region", RMG::FillShoreGap(Map(), Cell(6, 6), 5, true)
			&& Cell(6, 6)->IsoTileTypeIndex == 20 && grid(6, 6).MapRegionIndex == 0);
	}
	world.Reset();

	// A thin water cell: mask 0x1B (X - 1 / Y + 1, Y + 1, X + 1, X + 1 /
	// Y - 1).
	Cell(6, 6)->IsoTileTypeIndex = 21;
	Cell(5, 7)->IsoTileTypeIndex = 20;
	Cell(6, 7)->IsoTileTypeIndex = 20;
	Cell(7, 6)->IsoTileTypeIndex = 20;
	Cell(7, 5)->IsoTileTypeIndex = 20;
	{
		W20r::Grid grid;
		RMG::ClearThinWater(Map(), Cell(6, 6), 4, true);
		Check("ClearThinWater: cleared", Cell(6, 6)->IsoTileTypeIndex == 0xFFFF && Cell(6, 6)->SubTileIndex == 0
			&& grid(6, 6).MapRegionIndex == 4);
		CheckIs("ClearThinWater: a neighbour's mask again", grid(7, 6).unknown_40, 0x90);
	}
	Cell(6, 6)->IsoTileTypeIndex = 21;
	Cell(5, 7)->IsoTileTypeIndex = 0xFFFF;
	Cell(6, 7)->IsoTileTypeIndex = 0xFFFF;
	Cell(7, 5)->IsoTileTypeIndex = 0xFFFF;
	{
		W20r::Grid grid;
		RMG::ClearThinWater(Map(), Cell(6, 6), 4, true);
		Check("ClearThinWater: not thin", Cell(6, 6)->IsoTileTypeIndex == 21 && grid(6, 6).MapRegionIndex == 0);
	}
	world.Reset();
}

void TestShorePiece(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Tiles tiles;
	W20r::RowTile twelve(51, 1, 0);
	W20r::RowTile nine(48, 1, 0);
	W20r::RowTile ten(49, 1, 0);
	W20r::RowTile eleven(50, 1, 0);
	W20r::RowTile thirty(69, 1, 0);
	tiles.Put(51, &twelve.Type);
	tiles.Put(48, &nine.Type);
	tiles.Put(49, &ten.Type);
	tiles.Put(50, &eleven.Type);
	tiles.Put(69, &thirty.Type);
	DisplayClass::Instance.SetActiveFoundation(nullptr);
	MapSeedRandomizer = Randomizer(11u);

	// Mode 1, water at X + 1 only (0x02): the coast below is dry (count 1),
	// piece 12 at X - 1.
	Cell(7, 6)->IsoTileTypeIndex = 20;
	{
		W20r::Grid grid;
		Randomizer const before = MapSeedRandomizer;
		Check("PlaceShorePiece: mode 1", RMG::PlaceShorePiece(Map(), Cell(6, 6), 1, 0, false));
		Check("PlaceShorePiece: one draw", W20r::DrewTimes(before, 1));
		Check("PlaceShorePiece: piece 12 at X - 1", Cell(5, 6)->IsoTileTypeIndex == 51 && Cell(5, 6)->Level == 0
			&& Cell(6, 6)->IsoTileTypeIndex == 0xFFFF);
	}
	world.Reset();

	// Water at X + 1 and X + 1 / Y + 1 (0x06): the coast goes on one cell
	// (count 2): piece 9 + |draw % 3|.
	Cell(7, 6)->IsoTileTypeIndex = 20;
	Cell(7, 7)->IsoTileTypeIndex = 20;
	{
		W20r::Grid grid;
		int const draw = W20r::NextDraws(1)[0];
		int const expected = 40 + std::abs(draw % 3) + 9 - 1;
		Check("PlaceShorePiece: a longer coast", RMG::PlaceShorePiece(Map(), Cell(6, 6), 1, 0, false));
		CheckIs("PlaceShorePiece: piece 9 + draw % 3", Cell(5, 6)->IsoTileTypeIndex, expected);
	}
	world.Reset();

	// Mode 2, water at Y - 1 and X - 1 (0xA0), no X + 1 / Y - 1: piece 30
	// at the cell, over the shore piece there (5: direction 4 against 6).
	Cell(6, 5)->IsoTileTypeIndex = 20;
	Cell(5, 6)->IsoTileTypeIndex = 20;
	Cell(6, 6)->IsoTileTypeIndex = 45;
	{
		W20r::Grid grid;
		Check("PlaceShorePiece: mode 2", RMG::PlaceShorePiece(Map(), Cell(6, 6), 2, 0, false));
		CheckIs("PlaceShorePiece: piece 30 over the shore piece", Cell(6, 6)->IsoTileTypeIndex, 69);
	}
	// A shore piece of direction 2 there: turned too far, false.
	Cell(6, 6)->IsoTileTypeIndex = 48;
	{
		W20r::Grid grid;
		Check("PlaceShorePiece: turned too far", !RMG::PlaceShorePiece(Map(), Cell(6, 6), 2, 0, false));
		CheckIs("PlaceShorePiece: the piece kept", Cell(6, 6)->IsoTileTypeIndex, 48);
	}
	// No water near: true, nothing laid.
	world.Reset();
	{
		W20r::Grid grid;
		Check("PlaceShorePiece: no water", RMG::PlaceShorePiece(Map(), Cell(6, 6), 1, 0, false)
			&& Cell(5, 6)->IsoTileTypeIndex == 0xFFFF);
	}
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	world.Reset();
}

void TestBuildShores(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Tiles tiles;
	AStarClass::MapCellDimension = 16;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	Cell(5, 6)->IsoTileTypeIndex = 20;
	Cell(7, 6)->IsoTileTypeIndex = 20;
	std::size_t const walked = W20r::WalkedCells().size();
	MapSeedRandomizer = Randomizer(13u);
	Randomizer const before = MapSeedRandomizer;
	Check("BuildShores: true", RMG::BuildShores(Map(), 2, false));
	CheckIs("BuildShores: the gap filled", Cell(6, 6)->IsoTileTypeIndex, 20);
	Check("BuildShores: the rest as it was", Cell(6, 5)->IsoTileTypeIndex == 0xFFFF
		&& Cell(6, 7)->IsoTileTypeIndex == 0xFFFF);
	Check("BuildShores: a draw a cell in each piece walk", W20r::DrewTimes(before, static_cast<int>(2 * walked)));
	Check("BuildShores: its grid freed, placement cleared", RMG::Cells == nullptr
		&& DisplayClass::Instance.CurrentBuildingType == nullptr);
	world.Reset();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	TestTables();
	TestCliffMask(world);
	TestCliffPiece(world);
	TestBuildCliffs(world);
	TestShoreMask(world);
	TestShoreGaps(world);
	TestShorePiece(world);
	TestBuildShores(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20r_grid: all passed\n");
	return 0;
}
