#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "runtime/vectorclass.h"

// The random-map generator's passes over the whole map between its larger
// stages (wave 20a): water variety, cliff variety, single-cell cliff
// fixes and the spread of green ground. Ghidra FUN_ functions of the
// generator's code, named by behavior.

namespace {

// The region the grid gives `cell`, -1 without a grid.
int RecordRegion(CellStruct const & cell)
{
	if (RMG::Cells == nullptr) { // 0xABED10
		return -1;
	}
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X].MapRegionIndex; // 0x89C2DC; +0x38
}

void SetRecordRegion(CellStruct const & cell, int region)
{
	RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X].MapRegionIndex = region;
}

} // namespace

// gamemd 0x59C630 RMG::VaryWater() (?)
void RMG::VaryWater()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const water = IsometricTileTypeClass::WaterSet; // 0xAA0738, read again at each use in the original
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (cell->IsoTileTypeIndex != water || cell->SubTileIndex != 0) { // +0x38, +0x11A
			continue;
		}
		CellClass const * const east = cell->GetNeighbourCell(static_cast<FacingType>(2)); // 0x481810
		CellClass const * const south = cell->GetNeighbourCell(static_cast<FacingType>(4));
		CellClass const * const corner = cell->GetNeighbourCell(static_cast<FacingType>(3));
		bool const square = east->IsoTileTypeIndex == water && east->SubTileIndex == 0 && south->IsoTileTypeIndex == water
			&& south->SubTileIndex == 0 && corner->IsoTileTypeIndex == water && corner->SubTileIndex == 0;
		if (square && MapSeed_DrawScaled(2.3283064370807974e-09, 1.0, 10) != 1) { // 10 / (2^32 - 1): 1 .. 10, 0x7ED9E8
			// A 2 x 2 water piece: WaterSet + 0 .. 5 (a draw of 0 .. 239
			// over 40), or + 7 and + 6 for 240 and 241.
			int const draw = MapSeed_DrawScaled(5.6345015777355296e-08, 0.0, 0xF1); // 242 / (2^32 - 1), 0x7ED9E0
			int const piece = draw >= 0xF0 ? 0xF7 - draw : draw / 40;
			RMG::PlaceTile(water + piece, cell->MapCoords, RecordRegion(cell->MapCoords), -1); // 0x5A6C10; +0x24
			continue;
		}
		// A single cell: WaterSet + 8 .. 13 (a draw of 0 .. 200 over 40).
		int const draw = MapSeed_DrawScaled(4.679895938532403e-08, 0.0, 200); // 201 / (2^32 - 1), 0x7ED9D8
		cell->IsoTileTypeIndex = static_cast<unsigned>(draw) / 40 + 8 + water;
	}
}

// gamemd 0x5A1350 RMG::CliffVariant(int) (?)
int RMG::CliffVariant(int tile)
{
	// Each cliff piece of CliffSet (0xAA1020) and the ones it may become:
	// three of a kind (4 .. 6, 8 .. 10, 11 .. 13, 14 .. 16, 22 .. 24,
	// 34 .. 36), 28 and 29 swapped; any other piece stays.
	int const base = IsometricTileTypeClass::CliffSet;
	switch (tile - base) {
	case 4:
		return MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2) + 4 + base; // in line: 1 .. 2
	case 5:
		return MapSeed_RandomRanged(0, 1) * 2 + 4 + base; // in line
	case 6:
		return MapSeed_RandomRanged(0, 1) + 4 + base;
	case 8:
		return MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2) + 8 + base;
	case 9:
		return MapSeed_RandomRanged(0, 1) * 2 + 8 + base;
	case 10:
		return MapSeed_RandomRanged(0, 1) + 8 + base;
	case 11:
		return MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2) + 11 + base;
	case 12:
		return MapSeed_RandomRanged(0, 1) * 2 + 11 + base;
	case 13:
		return MapSeed_RandomRanged(0, 1) + 11 + base;
	case 14:
		return MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2) + 14 + base;
	case 15:
		return MapSeed_RandomRanged(0, 1) * 2 + 14 + base;
	case 16:
		return MapSeed_RandomRanged(0, 1) + 14 + base;
	case 22:
		return MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2) + 22 + base;
	case 23:
		return MapSeed_RandomRanged(0, 1) * 2 + 22 + base;
	case 24:
		return MapSeed_RandomRanged(0, 1) + 22 + base;
	case 28:
		return base + 29;
	case 29:
		return base + 28;
	case 34:
		return MapSeed_RandomRanged(1, 2) + 34 + base; // 0x598030
	case 35:
		return MapSeed_RandomRanged(0, 1) * 2 + 34 + base;
	case 36:
		return MapSeed_RandomRanged(0, 1) + 34 + base;
	default:
		return tile;
	}
}

// gamemd 0x5A17F0 RMG::VaryCliffs() (?)
void RMG::VaryCliffs()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		int const cliffs = IsometricTileTypeClass::CliffSet; // 0xAA1020
		if (cell->IsoTileTypeIndex < cliffs || cell->IsoTileTypeIndex >= cliffs + 40) { // +0x38
			continue;
		}
		CellClass const * const south = cell->GetNeighbourCell(static_cast<FacingType>(4)); // 0x481810
		CellClass const * const east = cell->GetNeighbourCell(static_cast<FacingType>(2));
		// A cliff tile seen from a later cell of the same tile (the south,
		// then the east neighbour, a smaller SubTileIndex) is laid again,
		// a variant of it, from that tile's first cell.
		CellClass const * const nears[2] = {south, east};
		for (CellClass const * near : nears) {
			if (cell->IsoTileTypeIndex != near->IsoTileTypeIndex
				|| static_cast<unsigned char>(near->SubTileIndex) >= static_cast<unsigned char>(cell->SubTileIndex)) { // +0x11A
				continue;
			}
			int const variant = CliffVariant(cell->IsoTileTypeIndex); // 0x5A1350
			if (variant == cell->IsoTileTypeIndex) {
				continue;
			}
			int const across = IsometricTileTypeClass::Array.Items[cell->IsoTileTypeIndex]->CellsAcross; // 0xA8ED2C; +0x2E4
			int const sub = static_cast<unsigned char>(near->SubTileIndex);
			CellStruct const origin{static_cast<short>(near->MapCoords.X - sub % across), static_cast<short>(near->MapCoords.Y - sub / across)};
			PlaceTile(variant, origin, RecordRegion(origin), -1); // 0x5A6C10
		}
	}
}

// gamemd 0x5A19E0 RMG::FixCliffCorners() (?)
void RMG::FixCliffCorners()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		CellClass * const southWest = cell->GetNeighbourCell(static_cast<FacingType>(5)); // 0x481810
		CellClass * const northEast = cell->GetNeighbourCell(static_cast<FacingType>(1));
		CellClass * const southEast = cell->GetNeighbourCell(static_cast<FacingType>(3));
		CellClass * const east = cell->GetNeighbourCell(static_cast<FacingType>(2));
		CellClass * const west = cell->GetNeighbourCell(static_cast<FacingType>(6));
		unsigned const mask = CliffMask(cell); // 0x579B70
		if (mask == 0x83) {
			// Half the time a blank east cell beside a cliff running down
			// the south east goes down 4 and joins this cell's region.
			if (CliffMask(southEast) == 0x83 && east->Tile_Is_Blank() && MapSeed_RandomRanged(0, 1) == 0) { // 0x486380; in line
				east->Level = static_cast<char>(east->Level - 4); // +0x11B
				if (Cells != nullptr) {
					SetRecordRegion(east->MapCoords, RecordRegion(cell->MapCoords));
				}
			}
		} else if (mask == 0x38) {
			if (CliffMask(southEast) == 0x38 && west->Tile_Is_Blank() && MapSeed_RandomRanged(0, 1) == 0) {
				west->Level = static_cast<char>(west->Level - 4);
				if (Cells != nullptr) {
					SetRecordRegion(west->MapCoords, RecordRegion(cell->MapCoords));
				}
			}
		} else if (mask == 0xE0 && CliffMask(southWest) == 0xE0 && CliffMask(northEast) == 0xE0 && cell->Tile_Is_Blank()) {
			// A blank cell in a notch goes up 4 into its west neighbour's
			// region.
			cell->Level = static_cast<char>(cell->Level + 4);
			if (Cells != nullptr) {
				SetRecordRegion(cell->MapCoords, RecordRegion(west->MapCoords));
			}
		}
	}
}

// gamemd 0x59B740 RMG::SpreadGreen() (?)
void RMG::SpreadGreen()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The blank cells beside green ones (a local list, 0x5AD820(0, null),
	// growing by 10000 in line); one in three of them (at most 1000) turn
	// green, picked at random, each adding its own blank neighbours.
	DynamicVectorClass<CellClass *> open(0, nullptr);
	open.CapacityIncrement = 10000;
	auto const addBlankNeighbours = [&](CellClass const * cell) {
		for (int facing = 0; facing < 8; facing += 2) {
			CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
			if (near->Tile_Is_Blank()) { // 0x486380
				open.AddItem(near); // in line, SetCapacity 0x5AD010 when full
			}
		}
	};
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (cell->Tile_Is_Green()) { // 0x4867B0
			addBlankNeighbours(cell);
		}
	}
	int turns = open.Count / 3;
	if (turns > 1000) {
		turns = 1000;
	}
	for (; turns > 0; --turns) {
		int const pick = MapSeed_RandomRanged(0, open.Count - 1); // in line, the same draw
		CellClass * const cell = open.Items[pick];
		if (pick < open.Count) { // the item taken out in line
			--open.Count;
			for (int i = pick; i < open.Count; ++i) {
				open.Items[i] = open.Items[i + 1];
			}
		}
		cell->IsoTileTypeIndex = IsometricTileTypeClass::GreenTile; // 0xAA0E18; +0x38
		addBlankNeighbours(cell);
	}
}
