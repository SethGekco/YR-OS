#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "object/objectclass.h"

#include <cstdlib>
#include <new>

// The random-map generator's cliff and shore passes (wave 20a): the
// builders walk every cell of the map, raise gaps in cliffs, fill gaps in
// shores, and lay cliff and shore pieces through the building-placement
// state of DisplayClass (CurrentBuildingType names the tile,
// SetCursorPos puts it at the cell). The functions are MapClass
// __thiscall functions of the generator's code that read the map through
// `this`; they are free functions taking the map here. Named by behavior.

namespace {

// The cell at `x`, `y` (MapClass::GetCellAt, in line in the callers: a
// cell the map lacks is InvalidCell, given the position).
CellClass * CellAtXY(MapClass const & map, int x, int y)
{
	return map.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

// IsInsideMap's test on a cell's position, as the callers have it inline.
bool InsideGenerator(CellClass const * cell)
{
	return RMG::IsInsideMap(cell->MapCoords); // +0x24
}

// The end of both builders: no tile being placed, the building being
// placed (if any) deleted through its destructor (slot 8, flag 1).
void ClearPlacement()
{
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuildingType = nullptr; // +0x11A8, 0x880990
	if (display.CurrentBuilding != nullptr) { // +0x11A4, 0x88098C
		delete display.CurrentBuilding;
		display.CurrentBuilding = nullptr;
	}
}

// The tile `index` of a set (the array's entry index - 1 past the set's
// first tile) becomes the tile being placed, put at `cell` moved by
// `offset` (DisplayClass::SetCursorPos on the one map).
void PutTile(int set, int index, CellClass const * cell, CellStruct const & offset)
{
	DisplayClass::Instance.CurrentBuildingType = IsometricTileTypeClass::Array.Items[set + index - 1]; // 0xA8ED2C
	CellStruct const at{static_cast<short>(offset.X + cell->MapCoords.X), static_cast<short>(offset.Y + cell->MapCoords.Y)};
	CellStruct result;
	DisplayClass::Instance.SetCursorPos(&result, &at); // 0x4A91B0 on 0x87F7E8; the answer is not read
}

// The inline walk over every cell: CellIteratorReset's stores, then
// CellIteratorNext until it answers null.
template<class Body>
void ForEachCell(MapClass & map, Body body)
{
	map.CellIteratorReset(); // 0x578350, in line
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (!body(cell)) {
			// The walk stops on the next round (one more CellIteratorNext,
			// which only moves the iterator on).
			map.CellIteratorNext();
			return;
		}
	}
}

} // namespace

// gamemd 0x579320 RMG::CliffOffsets initializer (?)
CellStruct const RMG::CliffOffsets[41] = {
	{0, 0}, // index 0: not written
	{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
	{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
	{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
	{0, 0}, {1, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
};

// gamemd 0x57A9C0 RMG::ShoreOffsets initializer (?)
CellStruct const RMG::ShoreOffsets[43] = {
	{0, 0}, // index 0: not written
	{0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -2}, {-1, -2}, {-1, -1}, {-1, -1}, {-1, 0}, {-1, 0},
	{-1, 0}, {-1, 0}, {-2, -1}, {-2, 0}, {-1, 0}, {-1, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
	{0, 0}, {-1, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, -1}, {0, 0},
	{0, -1}, {0, -1}, {-1, -1}, {-1, -1}, {-1, 0}, {-1, 0}, {0, 0}, {0, 0}, {0, -1}, {0, -1},
	{0, 0}, {0, 0},
};

int const RMG::ShoreGroups[42] = { // 0x82A7F4
	0, 0, 0, 1, 2, 3, 4, 4, 5, 5, 5, 6, 7, 8, 9, 9, 10, 10, 10, 11, 12,
	13, 14, 14, 15, 15, 15, 16, 17, 18, 19, 19, 20, 20, 21, 21, 22, 22, 23, 23, 24, 25,
};

int const RMG::ShoreDirections[42] = { // 0x82A89C
	4, 4, 4, 4, 4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0, 0, 0,
	0, 7, 7, 6, 6, 6, 6, 6, 6, 5, 5, 3, 3, 1, 1, 7, 7, 5, 5, 4, 4,
};

RMGCellDataStruct * RMG::NewGrid()
{
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	void * const block = ::operator new(static_cast<std::size_t>(count) * sizeof(RMGCellDataStruct), std::nothrow);
	if (block == nullptr) {
		return nullptr;
	}
	RMGCellDataStruct * const grid = static_cast<RMGCellDataStruct *>(block);
	for (int i = 0; i < count; ++i) {
		new (grid + i) RMGCellDataStruct(); // 0x58BDC0
	}
	return grid;
}

void RMG::DeleteGrid(RMGCellDataStruct * grid)
{
	::operator delete(grid); // 0x7C8B3D
}

// gamemd 0x579B70 RMG::CliffMask(CellClass const *) (?)
unsigned RMG::CliffMask(CellClass const * cell)
{
	MapClass const & map = MapClass::Instance; // 0x87F7E8
	int const level = cell->Level; // +0x11B, sign extended
	CellStruct const at = cell->MapCoords; // +0x24
	if (!map.CoordinatesLegal(at) || !CellAt(at)->unknown_bool_4A) { // in line; +0x4A
		return 0;
	}
	int const x = at.X;
	int const y = at.Y;
	// The eight neighbours are looked up first, all of them.
	CellClass const * const northEast = CellAtXY(map, x + 1, y - 1);
	CellClass const * const east = CellAtXY(map, x + 1, y);
	CellClass const * const southEast = CellAtXY(map, x + 1, y + 1);
	CellClass const * const south = CellAtXY(map, x, y + 1);
	CellClass const * const southWest = CellAtXY(map, x - 1, y + 1);
	CellClass const * const west = CellAtXY(map, x - 1, y);
	CellClass const * const northWest = CellAtXY(map, x - 1, y - 1);
	CellClass const * const north = CellAtXY(map, x, y - 1);
	auto const higher = [&](CellClass const * other) {
		return other->Level == level + 4 && !other->Tile_Is_Cliff(); // 0x4863D0
	};
	unsigned mask = 0;
	// (X - 1, Y - 1): the diamond test in line.
	if (map.CoordinatesLegal(CellStruct{static_cast<short>(x - 1), static_cast<short>(y - 1)}) && higher(northWest)) {
		mask = 0x40;
	}
	// The others through MapClass::CoordinatesLegal (0x568300) on the cell
	// plus an offset (CellStruct::operator+, 0x42D510).
	struct Side
	{
		short dx;
		short dy;
		CellClass const * cell;
		unsigned bit;
	};
	Side const sides[7] = {
		{0, -1, north, 0x80}, {1, -1, northEast, 0x01}, {-1, 0, west, 0x20}, {1, 0, east, 0x02},
		{-1, 1, southWest, 0x10}, {0, 1, south, 0x08}, {1, 1, southEast, 0x04},
	};
	for (Side const & side : sides) {
		CellStruct const near = at + CellStruct{side.dx, side.dy};
		if (map.CoordinatesLegal(near) && higher(side.cell)) {
			mask |= side.bit;
		}
	}
	return mask;
}

// gamemd 0x57B210 RMG::ShoreMask(MapClass const &, CellClass const *, int) (?)
unsigned RMG::ShoreMask(MapClass const & map, CellClass const * cell, int mode)
{
	int const waterSet = IsometricTileTypeClass::WaterSet; // 0xAA0738
	bool const wet = cell->Tile_Is_Water(); // 0x485060, asked first
	CellStruct const at = cell->MapCoords; // +0x24
	if (!IsInsideMap(at)) { // in line
		return 0;
	}
	if (mode == 0) {
		if (!cell->Tile_Is_Blank()) { // 0x486380
			return 0;
		}
	} else if (mode == 1 && waterSet <= cell->IsoTileTypeIndex && cell->IsoTileTypeIndex < waterSet + 14) { // +0x38
		return 0;
	}
	RMGCellDataStruct const * const record = CellAt(at);
	if (!record->unknown_bool_4A) { // +0x4A
		return 0;
	}
	if (record->unknown_40 >= 0) { // +0x40: the mask worked out before
		return static_cast<unsigned>(record->unknown_40);
	}
	// The neighbours straight from the map's cell array (512 a row; the
	// cell is inside the map, so they all lie in it).
	CellClass * const * const items = map.Cells.Items; // +0x13C
	int const index = at.Y * 0x200 + at.X;
	auto const water = [&](int offset) {
		CellClass const * const other = items[index + offset];
		return other != nullptr ? other->Tile_Is_Water() : wet;
	};
	unsigned mask = water(-0x201) ? 0x40 : 0;
	if (water(-0x200)) {
		mask |= 0x80;
	}
	if (water(-0x1FF)) {
		mask |= 0x01;
	}
	if (water(-1)) {
		mask |= 0x20;
	}
	if (water(1)) {
		mask |= 0x02;
	}
	if (water(0x1FF)) {
		mask |= 0x10;
	}
	if (water(0x200)) {
		mask |= 0x08;
	}
	if (water(0x201)) {
		mask |= 0x04;
	}
	return mask;
}

// gamemd 0x57B440 RMG::LayTile(MapClass &, int, int, int, int, bool *, bool) (?)
bool RMG::LayTile(MapClass & map, int low, int high, int level, int region, bool * ok, bool anyRegion)
{
	DisplayClass & display = DisplayClass::Instance;
	ObjectTypeClass * const placing = display.CurrentBuildingType; // +0x11A8
	if (placing->WhatAmI() != AbstractType::IsotileType) { // slot 11
		return false;
	}
	IsometricTileTypeClass * const type = static_cast<IsometricTileTypeClass *>(placing);
	if (anyRegion) {
		region = 0;
	}
	IsoTileFile const * const file = type->GetTileFile(); // slot 39 (+0x9C)
	if (file == nullptr) {
		return false;
	}
	int const shore = IsometricTileTypeClass::ShorePieces; // 0xABAD28
	for (int y = 0; y < type->CellsDown; ++y) { // +0x2E8
		for (int x = 0; x < type->CellsAcross; ++x) { // +0x2E4
			CellStruct const center = display.CurrentFoundation_CenterCell; // +0x1174
			CellStruct const at{static_cast<short>(center.X + x), static_cast<short>(center.Y + y)};
			if (!map.CoordinatesLegal(at)) { // in line
				continue;
			}
			CellClass * const cell = map.GetCellAt(at); // in line
			int const subTile = type->CellsAcross * y + x;
			IsoTileCellImage const * const picture = file->Cell(subTile);
			if (picture == nullptr) {
				continue;
			}
			int owner = Region2(&at); // 0x5A00C0, asked in both cases
			if (anyRegion) {
				owner = 0;
			}
			// The kinds of the shore piece there and the one being laid
			// (outside 0 .. 41 for other tiles).
			int const there = cell->IsoTileTypeIndex - shore; // +0x38
			int const laying = type->ArrayIndex - shore;      // +0x294
			auto const inPieces = [](int piece) { return piece >= 0 && piece <= 41; };
			bool checkDirections;
			if (!anyRegion && owner >= 1 && owner != region && region != -1) {
				// Another region's cell.
				if (cell->Tile_Is_Blank()) {
					SetRegion2(&at, region); // 0x5A0090
					checkDirections = false;
				} else if (!inPieces(there) || !inPieces(laying) || ShoreGroups[there] != ShoreGroups[laying]) {
					*ok = false;
					return false;
				} else {
					// A quirk kept: a piece of the same group there ends
					// the whole tile with true, the cells after it not laid.
					return true;
				}
			} else if (owner == region) {
				checkDirections = true;
			} else if (cell->Tile_Is_Blank()) {
				SetRegion2(&at, region);
				checkDirections = false;
			} else if (region == -1) {
				continue;
			} else {
				*ok = false;
				return false;
			}
			if (checkDirections && inPieces(there) && inPieces(laying)) {
				int const turn = std::abs(ShoreDirections[there] - ShoreDirections[laying]);
				if (2 < turn && turn < 6) {
					*ok = false;
					return false;
				}
			}
			if (cell->Tile_Is_Blank() || (low <= cell->IsoTileTypeIndex && cell->IsoTileTypeIndex <= high)) {
				cell->IsoTileTypeIndex = type->ArrayIndex;           // +0x38
				cell->SubTileIndex = static_cast<char>(subTile);    // +0x11A
				// Byte arithmetic: the picture's height (+0x28) plus the
				// level's low byte.
				cell->Level = static_cast<char>(picture->unknown_28 + static_cast<char>(level)); // +0x11B
				continue;
			}
			if ((cell->Tile_Is_Shore() && MapClass::IsCliffTile(type->ArrayIndex, subTile)) // 0x4865B0, 0x578D80
				|| (shore <= type->ArrayIndex && type->ArrayIndex < shore + 42 && cell->Tile_Is_Cliff())) { // 0x4863D0
				*ok = false;
			}
			return false;
		}
	}
	return true;
}

// gamemd 0x579010 RMG::RaiseCliffGap(CellClass *, int) (?)
bool RMG::RaiseCliffGap(CellClass * cell, int region)
{
	MapClass const & map = MapClass::Instance;
	unsigned const mask = CliffMask(cell) & 0xFF;
	int const x = cell->MapCoords.X;
	int const y = cell->MapCoords.Y;
	bool gap = (mask & 0xA0) == 0xA0 && (mask & 0x11) == 0x11;
	// A side whose neighbour on the same line has the opposite side.
	if ((mask & 0x20) != 0 && (CliffMask(CellAtXY(map, x + 1, y)) & 0x02) != 0) {
		gap = true;
	}
	if ((mask & 0x02) != 0 && (CliffMask(CellAtXY(map, x - 1, y)) & 0x20) != 0) {
		gap = true;
	}
	if ((mask & 0x08) != 0 && (CliffMask(CellAtXY(map, x, y - 1)) & 0x80) != 0) {
		gap = true;
	}
	if ((mask & 0x80) != 0 && (CliffMask(CellAtXY(map, x, y + 1)) & 0x08) != 0) {
		gap = true;
	}
	if ((mask & 0x11) == 0x11 && ((mask & 0x0A) != 0x0A || (mask & 0xE0) != 0)
		&& ((mask & 0xA0) != 0xA0 || (mask & 0x0E) != 0)) {
		gap = true;
	}
	if ((mask & 0x44) == 0x44 && ((mask & 0x28) != 0x28 || (mask & 0x83) != 0)
		&& ((mask & 0x82) != 0x82 || (mask & 0x38) != 0)) {
		gap = true;
	}
	if ((mask & 0x2C) == 0x24 || (mask & 0xA1) == 0x21 || (mask & 0x1A) == 0x12 || (mask & 0xC2) == 0x42
		|| (mask & 0x0B) == 0x09 || (mask & 0x68) == 0x48 || (mask & 0x86) == 0x84 || (mask & 0xB0) == 0x90) {
		gap = true;
	}
	if ((mask & 0x88) != 0x88 && (mask & 0x22) != 0x22 && !gap) {
		return true;
	}
	CellStruct const at = cell->MapCoords;
	int const owner = Region2(&at); // 0x5A00C0
	if (owner > 0 && owner != region && region != -1) {
		return false;
	}
	cell->Level = static_cast<char>(cell->Level + 4); // +0x11B
	SetRegion2(&at, region); // 0x5A0090
	for (int facing = 0; facing < 8; ++facing) {
		RaiseCliffGap(cell->GetNeighbourCell(static_cast<FacingType>(facing)), region); // 0x481810
	}
	return true;
}

// gamemd 0x579620 RMG::PlaceCliffPiece(MapClass &, CellClass *, int) (?)
bool RMG::PlaceCliffPiece(MapClass & map, CellClass * cell, int region)
{
	int const draw = MapSeed_RandomRanged(0, 5); // 0x598030
	unsigned const mask = CliffMask(cell);
	int const x = cell->MapCoords.X;
	int const y = cell->MapCoords.Y;
	int piece = -1;
	bool chosen = false; // a piece named outright (the jump past the < 1 test)
	if ((mask & 0xA0) == 0xA0) {
		unsigned const below = CliffMask(CellAtXY(map, x, y + 1));
		unsigned const after = CliffMask(CellAtXY(map, x + 1, y));
		if ((below & 0x20) != 0 || (after & 0x80) != 0) {
			piece = 0x22;
			chosen = true;
		} else {
			piece = draw % 3 + 9;
		}
	} else if ((mask & 0x82) == 0x82) {
		piece = 0x27;
		chosen = true;
	} else if ((mask & 0x0A) == 0x0A) {
		piece = 0x21;
		chosen = true;
	} else if ((mask & 0x28) == 0x28) {
		piece = 0x28;
		chosen = true;
	} else {
		bool side = false; // a straight side gave a piece
		if ((mask & 0x02) != 0) {
			unsigned const below = CliffMask(CellAtXY(map, x, y + 1)) & 0xFF;
			unsigned const corner = CliffMask(CellAtXY(map, x + 1, y + 1));
			if ((mask & 0x04) == 0 || (mask & 0x18) != 0 || (below & 0x0A) == 0x0A) {
				piece = ((mask & 0x0C) == 0 && (corner & 0x02) == 0 && (draw & 1) != 0) ? 1 : 0x26;
				chosen = true;
			} else {
				// |draw % 3| (the draw is not negative).
				piece = std::abs(draw % 3) + 0x23;
				side = true;
			}
		} else if ((mask & 0x20) != 0) {
			unsigned const below = CliffMask(CellAtXY(map, x, y + 1)) & 0xFF;
			if ((mask & 0x10) == 0 || (mask & 0x0C) != 0 || (below & 0x28) == 0x28) {
				piece = 0x12;
				chosen = true;
			} else {
				piece = draw % 3 + 0x0F;
				side = true;
			}
		} else if ((mask & 0x08) != 0) {
			unsigned const after = CliffMask(CellAtXY(map, x + 1, y)) & 0xFF;
			unsigned const corner = CliffMask(CellAtXY(map, x + 1, y + 1));
			if ((mask & 0x04) == 0 || (mask & 0x03) != 0 || (after & 0x0A) == 0x0A) {
				piece = ((mask & 0x06) == 0 && (corner & 0x08) == 0 && (draw & 1) != 0) ? 0x15 : 0x1A;
				chosen = true;
			} else {
				piece = draw % 3 + 0x17;
				side = true;
			}
		} else if ((mask & 0x80) != 0) {
			unsigned const after = CliffMask(CellAtXY(map, x + 1, y)) & 0xFF;
			if ((mask & 0x01) == 0 || (mask & 0x06) != 0 || (after & 0x82) == 0x82) {
				piece = 8;
				chosen = true;
			} else {
				piece = draw % 3 + 5;
				side = true;
			}
		}
		// A side's piece is never -1 (the test after it is kept: -1 would
		// go on to the corners).
		if (!chosen && !(side && piece != -1)) {
			// The corners.
			if ((mask & 0x01) != 0) {
				piece = 2;
				chosen = true;
			} else if ((mask & 0x04) != 0) {
				piece = (draw & 1) + 0x1D;
			} else if ((mask & 0x10) != 0) {
				piece = 0x16;
				chosen = true;
			} else if ((mask & 0x40) == 0) {
				return true;
			} else {
				piece = draw % 3 + 0x0C;
			}
		}
	}
	if (!chosen && piece < 1) {
		return true;
	}
	PutTile(IsometricTileTypeClass::CliffSet, piece, cell, CliffOffsets[piece]); // 0xAA1020; 0xABDDA4
	bool placed = true;
	bool const laid = LayTile(map, 0, 0, cell->Level, region, &placed, false); // +0x11B
	return laid || placed;
}

// gamemd 0x578E60 RMG::BuildCliffs(MapClass &, int, int) (?)
bool RMG::BuildCliffs(MapClass & map, int unused, int region)
{
	(void)unused;
	bool ok = true;
	bool ownGrid = false;
	if (Cells == nullptr) { // 0xABED10
		Cells = NewGrid();
		ownGrid = true;
	}
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
	for (int i = 0; i < count; ++i) {
		CellAt(i)->unknown_bool_4A = true; // 0x58C2C0; +0x4A
	}
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	ForEachCell(map, [&](CellClass * cell) {
		ok = RaiseCliffGap(cell, region);
		return ok;
	});
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr && ok; cell = map.CellIteratorNext()) {
		if (cell->SlopeIndex == 0 && cell->Tile_Is_Blank()) { // +0x11C; 0x486380
			ok = PlaceCliffPiece(map, cell, region);
		}
	}
	ClearPlacement();
	if (ownGrid) {
		DeleteGrid(Cells);
		Cells = nullptr;
	}
	return ok;
}

// gamemd 0x57A430 RMG::FillShoreGap(MapClass &, CellClass *, int, bool) (?)
bool RMG::FillShoreGap(MapClass & map, CellClass * cell, int region, bool anyRegion)
{
	CellStruct const at = cell->MapCoords;
	RMGCellDataStruct * const record = CellAt(at);
	record->unknown_40 = static_cast<int>(ShoreMask(map, cell, 2)); // +0x40
	unsigned const mask = ShoreMask(map, cell, 0);
	if (static_cast<int>(mask) <= 0) {
		return true;
	}
	int const x = at.X;
	int const y = at.Y;
	bool gap = mask == 0x0B || mask == 0x1A;
	if (((mask & 0xA0) == 0xA0 && (mask & 0x11) == 0) || ((mask & 0x82) == 0x82 && (mask & 0x44) == 0)
		|| ((mask & 0x0A) == 0x0A && (mask & 0x11) == 0) || ((mask & 0x28) == 0x28 && (mask & 0x44) == 0)) {
		gap = true;
	}
	if ((mask & 0x20) != 0) {
		unsigned const one = ShoreMask(map, CellAtXY(map, x + 1, y), 0);
		unsigned const two = ShoreMask(map, CellAtXY(map, x + 2, y), 0);
		if ((one & 0x02) != 0 || (two & 0x02) != 0) {
			gap = true;
		}
	}
	if ((mask & 0x02) != 0) {
		unsigned const one = ShoreMask(map, CellAtXY(map, x - 1, y), 0);
		unsigned const two = ShoreMask(map, CellAtXY(map, x - 2, y), 0);
		if ((one & 0x20) != 0 || (two & 0x20) != 0) {
			gap = true;
		}
	}
	if ((mask & 0x08) != 0) {
		unsigned const one = ShoreMask(map, CellAtXY(map, x, y - 1), 0);
		unsigned const two = ShoreMask(map, CellAtXY(map, x, y - 2), 0);
		if ((one & 0x80) != 0 || (two & 0x80) != 0) {
			gap = true;
		}
	}
	if ((mask & 0x80) != 0) {
		unsigned const one = ShoreMask(map, CellAtXY(map, x, y + 1), 0);
		unsigned const two = ShoreMask(map, CellAtXY(map, x, y + 2), 0);
		if ((one & 0x08) != 0 || (two & 0x08) != 0) {
			gap = true;
		}
	}
	if ((mask & 0x88) != 0x88 && (mask & 0x22) != 0x22 && !gap) {
		return true;
	}
	int const owner = Region2(&at); // 0x5A00C0
	if (owner > 0 && owner != region && !anyRegion) {
		return false;
	}
	cell->SubTileIndex = 0;                                          // +0x11A
	cell->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet;       // +0x38; 0xAA0738
	SetRegion2(&at, anyRegion ? 0 : region);                         // 0x5A0090
	for (int facing = 0; facing < 8; ++facing) {
		CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
		if (InsideGenerator(near)) {
			CellAt(near->MapCoords)->unknown_40 = -1;
			FillShoreGap(map, near, region, anyRegion);
		}
	}
	return true;
}

// gamemd 0x57A320 RMG::ClearThinWater(MapClass &, CellClass *, int, bool) (?)
void RMG::ClearThinWater(MapClass & map, CellClass * cell, int region, bool setRegion)
{
	int const waterSet = IsometricTileTypeClass::WaterSet; // 0xAA0738
	if (cell->IsoTileTypeIndex < waterSet || cell->IsoTileTypeIndex >= waterSet + 12) { // +0x38
		return;
	}
	unsigned const mask = ShoreMask(map, cell, 2);
	if (mask != 0xC7 && mask != 0x7C && mask != 0xF1 && mask != 0x1F && mask != 0xC6 && mask != 0x6C
		&& mask != 0xB1 && mask != 0x1B) {
		return;
	}
	cell->IsoTileTypeIndex = 0xFFFF; // +0x38: no tile
	cell->SubTileIndex = 0;          // +0x11A
	if (setRegion) {
		CellAt(cell->MapCoords)->MapRegionIndex = region; // +0x38
	}
	for (int facing = 0; facing < 8; ++facing) {
		CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
		if (InsideGenerator(near)) {
			RMGCellDataStruct * const record = CellAt(near->MapCoords);
			record->unknown_40 = -1;
			record->unknown_40 = static_cast<int>(ShoreMask(map, near, 2));
		}
	}
}

// gamemd 0x57ACF0 RMG::PlaceShorePiece(MapClass &, CellClass *, int, int, bool) (?)
bool RMG::PlaceShorePiece(MapClass & map, CellClass * cell, int mode, int region, bool anyRegion)
{
	int const draw = MapSeed_RandomRanged(0, 5); // 0x598030
	unsigned const mask = ShoreMask(map, cell, mode == 2 ? 1 : 0);
	if (mask == 0) {
		return true;
	}
	// The water along the coast: from `first` (the cell's neighbour that
	// way) and `second` (first's neighbour the other way), both step on in
	// `step` while first is dry and second wet; the count of steps from 1.
	auto const coast = [&](FacingType firstWay, FacingType secondWay, FacingType step) {
		int count = 1;
		CellClass * first = cell->GetNeighbourCell(firstWay); // 0x481810
		CellClass * second = first->GetNeighbourCell(secondWay);
		bool firstWet = first->Tile_Is_Water();
		bool secondWet = second->Tile_Is_Water();
		while (!firstWet && secondWet) {
			++count;
			first = first->GetNeighbourCell(step);
			second = second->GetNeighbourCell(step);
			firstWet = first->Tile_Is_Water();
			secondWet = second->Tile_Is_Water();
		}
		return count;
	};
	int piece;
	if (mode == 2) {
		// Mode 2 (a cell that is not a water tile): its own set of pieces.
		if ((mask & 0xA0) == 0xA0) {
			piece = (mask & 0x11) != 0x11 ? ((mask & 0x01) != 0 ? 0x15 : 0x1E) : (draw & 1) + 0x17;
		} else if ((mask & 0x82) == 0x82) {
			piece = (mask & 0x44) != 0x44 ? ((mask & 0x04) != 0 ? 0x0E : 0x16) : (draw & 1) + 0x0F;
		} else if ((mask & 0x0A) == 0x0A) {
			piece = (mask & 0x11) != 0x11 ? ((mask & 0x01) != 0 ? 0x0D : 0x06) : (draw & 1) + 0x07;
		} else if ((mask & 0x28) == 0x28) {
			piece = (mask & 0x44) != 0x44 ? ((mask & 0x04) != 0 ? 0x05 : 0x1D) : (draw & 1) + 0x1F;
		} else {
			return true;
		}
	} else {
		piece = -1;
		bool chosen = false;
		if ((mask & 0x02) != 0) {
			int const count = coast(FacingType::South, FacingType::East, FacingType::South);
			if (((count & 1) != 0 && (mask & 0x80) == 0) || (mask & 0x04) == 0 || (mask & 0x18) != 0) {
				piece = 0x0C;
				chosen = true;
			} else {
				piece = std::abs(draw % 3) + 9;
			}
		} else if ((mask & 0x20) != 0) {
			int const count = coast(FacingType::South, FacingType::West, FacingType::South);
			if (((count & 1) != 0 && (mask & 0x80) == 0) || (mask & 0x10) == 0 || (mask & 0x0C) != 0) {
				piece = 0x1C;
				chosen = true;
			} else {
				piece = draw % 3 + 0x19;
			}
		} else if ((mask & 0x08) != 0) {
			int const count = coast(FacingType::East, FacingType::South, FacingType::East);
			if ((count & 1) != 0 || (mask & 0x04) == 0 || (mask & 0x03) != 0) {
				piece = 4;
				chosen = true;
			} else {
				piece = draw % 3 + 1;
			}
		} else if ((mask & 0x80) != 0) {
			int const count = coast(FacingType::East, FacingType::North, FacingType::East);
			if ((count & 1) != 0 || (mask & 0x01) == 0 || (mask & 0x06) != 0) {
				piece = 0x14;
				chosen = true;
			} else {
				piece = draw % 3 + 0x11;
			}
		}
		// A side's piece is never -1; -1 (no side) goes on to the corners.
		if (!chosen && piece == -1) {
			if ((mask & 0x01) != 0) {
				piece = (draw & 1) + 0x23;
			} else if ((mask & 0x04) != 0) {
				piece = (draw & 1) + 0x21;
			} else if ((mask & 0x10) != 0) {
				piece = (draw & 1) + 0x27;
			} else if ((mask & 0x40) != 0) {
				piece = (draw & 1) + 0x25;
			} else {
				return true;
			}
		}
		if (!chosen && piece < 1) {
			return true;
		}
	}
	PutTile(IsometricTileTypeClass::ShorePieces, piece, cell, ShoreOffsets[piece]); // 0xABAD28; 0xABDB64
	bool placed = true;
	int low;
	int high;
	if (mode == 1) {
		low = 0;
		high = 0;
	} else if (mode == 2) {
		low = IsometricTileTypeClass::ShorePieces;
		high = IsometricTileTypeClass::ShorePieces + 0x29;
	} else {
		return true;
	}
	LayTile(map, low, high, cell->Level, region, &placed, anyRegion); // +0x11B; the answer is not read
	return placed;
}

// gamemd 0x57A0C0 RMG::BuildShores(MapClass &, int, bool) (?)
bool RMG::BuildShores(MapClass & map, int region, bool anyRegion)
{
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	bool ownGrid = false;
	if (Cells == nullptr) { // 0xABED10
		Cells = NewGrid();
		ownGrid = true;
	}
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
	for (int i = 0; i < count; ++i) {
		CellAt(i)->unknown_40 = -1; // 0x58C2C0; +0x40
	}
	bool ok = true;
	ForEachCell(map, [&](CellClass * cell) {
		ok = FillShoreGap(map, cell, region, anyRegion);
		return ok;
	});
	// This walk runs while the last answer is true; it gives none.
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr && ok; cell = map.CellIteratorNext()) {
		ClearThinWater(map, cell, region, anyRegion);
	}
	if (ok) {
		ForEachCell(map, [&](CellClass * cell) {
			ok = PlaceShorePiece(map, cell, 1, region, anyRegion);
			return ok;
		});
	}
	if (ok) {
		ForEachCell(map, [&](CellClass * cell) {
			ok = PlaceShorePiece(map, cell, 2, region, anyRegion);
			return ok;
		});
	}
	ClearPlacement();
	if (ownGrid) {
		DeleteGrid(Cells);
		Cells = nullptr;
	}
	return ok;
}

// gamemd 0x57A900 RMG::ShoreRunLength(CellClass *, int) (?)
int RMG::ShoreRunLength(CellClass * cell, int direction)
{
	// The side by the direction's half (a table on the stack).
	int const sides[4] = {2, 4, 2, 4};
	FacingType const side = static_cast<FacingType>(sides[direction / 2]);
	CellClass * along = cell->GetNeighbourCell(side);                                  // 0x481810
	CellClass * beyond = along->GetNeighbourCell(static_cast<FacingType>(direction));
	int count = 1;
	// Both cells are asked each round, the first one first.
	bool dry = !along->Tile_Is_Water(); // 0x485060
	bool wet = beyond->Tile_Is_Water();
	while (dry && wet) {
		++count;
		along = along->GetNeighbourCell(side);
		beyond = beyond->GetNeighbourCell(side);
		dry = !along->Tile_Is_Water();
		wet = beyond->Tile_Is_Water();
	}
	return count;
}

// gamemd 0x5856B0 RMG::BuildShoresFrom(MapClass &, CellStruct const *) (?)
bool RMG::BuildShoresFrom(MapClass & map, CellStruct const * start)
{
	// The walks are the global map's (0x87F7E8, CellIteratorReset's stores
	// in line); the passes get `map`.
	MapClass & walk = MapClass::Instance;
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	bool ownGrid = false;
	if (Cells == nullptr) { // 0xABED10
		Cells = NewGrid();  // null when it cannot be had (quirk kept: the records below are then written through it)
		ownGrid = true;
	}
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		CellAt(i)->unknown_bool_4A = true; // 0x58C2C0; +0x4A
		CellAt(i)->unknown_40 = -1;        // +0x40
	}
	bool ok = true;
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) { // 0x578290
		ok = FillShoreGap(map, cell, 0, false); // 0x57A430
	}
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) {
		ClearThinWater(map, cell, 0, false); // 0x57A320
	}
	MarkArea(map, start, true); // 0x585930
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) {
		ok = PlaceShorePiece(map, cell, 1, 0, false); // 0x57ACF0
	}
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) {
		ok = PlaceShorePiece(map, cell, 2, 0, false);
	}
	ClearPlacement();
	for (int i = 0; i < count; ++i) {
		CellAt(i)->unknown_bool_4A = true;
	}
	if (ownGrid) {
		DeleteGrid(Cells); // 0x7C8B3D
		Cells = nullptr;
	}
	return ok;
}

// gamemd 0x585D00 RMG::BuildCliffsFrom(MapClass &, CellStruct const *) (?)
bool RMG::BuildCliffsFrom(MapClass & map, CellStruct const * start)
{
	MapClass & walk = MapClass::Instance; // 0x87F7E8, as BuildShoresFrom
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	bool ok = true;
	bool ownGrid = false;
	if (Cells == nullptr) { // 0xABED10
		Cells = NewGrid();
		ownGrid = true;
	} else {
		// Only a grid that was there has its records opened.
		for (int i = 0; i < count; ++i) {
			CellAt(i)->unknown_bool_4A = true; // 0x58C2C0; +0x4A
		}
	}
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) { // 0x578290
		ok = RaiseCliffGap(cell, 0); // 0x579010 (`map` in ECX, not read)
	}
	MarkArea(map, start, false); // 0x585930
	walk.CellIteratorReset();
	for (CellClass * cell = walk.CellIteratorNext(); cell != nullptr && ok; cell = walk.CellIteratorNext()) {
		if (cell->SlopeIndex == 0 && cell->Tile_Is_Blank()) { // +0x11C; 0x486380
			ok = PlaceCliffPiece(map, cell, 0); // 0x579620
		}
	}
	ClearPlacement();
	for (int i = 0; i < count; ++i) {
		CellAt(i)->unknown_bool_4A = true;
	}
	if (ownGrid) {
		DeleteGrid(Cells); // 0x7C8B3D
		Cells = nullptr;
	}
	return ok;
}
