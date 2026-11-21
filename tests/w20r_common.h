#pragma once

// What the wave 20a random-map generator tests share (not a game
// function): the W10a world (16 x 16 cells; the generator's map is
// MapWidth 4, MapLimit 26, the cells with 4 < X + Y <= 26 and X, Y less
// than 4 apart), a grid of 16 records a row whose records carry their
// cells' positions inside the map ((0, 0) outside, as the generator's
// setup leaves them), the theater's tile sets moved to known places, and a
// tile type array of fillers (no picture) with chosen tiles in it.

#include "w10a_world.h"

#include "astar/astarclass.h"
#include "display/displayclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/randomizer.h"

#include <vector>

namespace W20r {

using W10a::Check;
using W10a::CheckIs;

inline CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

inline CellClass * Cell(int x, int y)
{
	return MapClass::Instance.GetCellAt(At(x, y));
}

// Inside the generator's map (by hand: the W10a diamond).
inline bool Inside(int x, int y)
{
	return x + y > 4 && x - y < 4 && y - x < 4 && x + y <= 26;
}

// The tile sets: water 20 (14 tiles), shore pieces 40 (42), cliffs 100
// (40), the green tile 200; the rest far away or absent.
struct TileSets
{
	using T = IsometricTileTypeClass;
	int Saved[16];

	TileSets()
	{
		int * const sets[16] = {&T::WaterSet, &T::ShorePieces, &T::CliffSet, &T::GreenTile, &T::ClearToGreenLat,
			&T::WaterfallEast, &T::WaterfallWest, &T::WaterfallSouth, &T::WaterfallNorth, &T::CliffRamps,
			&T::WaterCaves, &T::BridgeSet, &T::WoodBridgeSet, &T::DestroyableCliffs, &T::WaterCliffs, &T::RampBase};
		int const values[16] = {20, 40, 100, 200, 3000, 3100, 3110, 3120, 3130, -1, -1, -1, -1, -1, -1, 3200};
		for (int i = 0; i < 16; ++i) {
			Saved[i] = *sets[i];
			*sets[i] = values[i];
		}
	}
	~TileSets()
	{
		int * const sets[16] = {&T::WaterSet, &T::ShorePieces, &T::CliffSet, &T::GreenTile, &T::ClearToGreenLat,
			&T::WaterfallEast, &T::WaterfallWest, &T::WaterfallSouth, &T::WaterfallNorth, &T::CliffRamps,
			&T::WaterCaves, &T::BridgeSet, &T::WoodBridgeSet, &T::DestroyableCliffs, &T::WaterCliffs, &T::RampBase};
		for (int i = 0; i < 16; ++i) {
			*sets[i] = Saved[i];
		}
	}
};

// A grid of 16 x 16 records (RMG::NewGrid), the records of the map's
// cells carrying their positions; the generator's map 4 / 26.
struct Grid
{
	int Dimension;
	RMGCellDataStruct * Records;

	int Offsets[8];

	Grid() : Dimension(AStarClass::MapCellDimension)
	{
		AStarClass::MapCellDimension = 16;
		// The per-cell steps for 16 records a row (north clockwise).
		int const steps[8] = {-16, -15, 1, 17, 16, 15, -1, -17};
		for (int i = 0; i < 8; ++i) {
			Offsets[i] = AStarClass::CellIndexOffsets[i];
			AStarClass::CellIndexOffsets[i] = steps[i];
		}
		RMG::MapWidth = 4;
		RMG::MapLimit = 26;
		// Two spare rows of records: with MapWidth 8 the map's edge cells
		// have neighbours at Y 16 (x + y <= 26, y - x < 8), which a game
		// grid has but 16 x 16 records do not.
		AStarClass::MapCellDimension = 18;
		Records = RMG::NewGrid();
		AStarClass::MapCellDimension = 16;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (Inside(x, y)) {
					Records[y * 16 + x].Coords = At(x, y);
				}
			}
		}
		RMG::Cells = Records;
	}
	~Grid()
	{
		RMG::Cells = nullptr;
		RMG::DeleteGrid(Records);
		AStarClass::MapCellDimension = Dimension;
		for (int i = 0; i < 8; ++i) {
			AStarClass::CellIndexOffsets[i] = Offsets[i];
		}
	}
	RMGCellDataStruct & operator()(int x, int y) { return Records[y * 16 + x]; }
};

// A tile file of one row of `count` cells, the pictures' heights given.
struct RowTile
{
	W10a::TileFile File;
	IsometricTileTypeClass Type;

	RowTile(int index, int count, int height0, int height1 = 0) : File(count)
	{
		File.Header.CellsAcross = count;
		File.Header.CellsDown = 1;
		File.Images[0].unknown_28 = static_cast<char>(height0);
		File.Images[1].unknown_28 = static_cast<char>(height1);
		Type.ArrayIndex = index;
		Type.CellsAcross = count;
		Type.CellsDown = 1;
		Type.Image = File.AsImage();
	}
	~RowTile() { Type.Image = nullptr; }
};

// IsometricTileTypeClass::Array lent 160 entries, all a filler without a
// picture but those set with Put.
struct Tiles
{
	IsometricTileTypeClass Filler;
	std::vector<IsometricTileTypeClass *> Items;
	W10a::LentArray<IsometricTileTypeClass *> * Lent;

	Tiles() : Items(160, &Filler)
	{
		Lent = new W10a::LentArray<IsometricTileTypeClass *>(IsometricTileTypeClass::Array, Items.data(), 160);
	}
	~Tiles() { delete Lent; }
	void Put(int index, IsometricTileTypeClass * type) { Items[static_cast<std::size_t>(index)] = type; }
};

// The draws MapSeed_RandomRanged(0, 5) would give next, the generator's
// Randomizer left as it was (a captured twin).
inline std::vector<int> NextDraws(int count)
{
	Randomizer const saved = MapSeedRandomizer;
	std::vector<int> draws;
	for (int i = 0; i < count; ++i) {
		draws.push_back(MapSeed_RandomRanged(0, 5));
	}
	MapSeedRandomizer = saved;
	return draws;
}

// Whether the generator's Randomizer moved on by exactly `count` raw draws
// from `before`.
inline bool DrewTimes(Randomizer before, int count)
{
	for (int i = 0; i < count; ++i) {
		before.Random();
	}
	Randomizer now = MapSeedRandomizer;
	return before.Random() == now.Random() && before.Random() == now.Random();
}

// The cells the map's cell walk visits (CellIteratorNext from a reset).
inline std::vector<CellClass *> WalkedCells()
{
	MapClass & map = MapClass::Instance;
	std::vector<CellClass *> cells;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		cells.push_back(cell);
	}
	return cells;
}

} // namespace W20r
