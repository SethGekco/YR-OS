#include "mapseed/mapregionclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"

#include <cstdlib>

// The random-map generator's ramps between two regions of different
// levels (wave 20a): the seven placers and the dispatcher that picks one.
// Ghidra FUN_ functions of the generator's code, named by behavior.

namespace {

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

// The cells x in [x0, x1) of the rows y in [y0, y1) (as shorts) that are
// inside the generator's map join `region`; their level becomes `self`'s
// or, without `self`, that of region `region` (RMG::FindRegion).
void Claim(int x0, int x1, int y0, int y1, int region, MapRegionClass const * self)
{
	for (int y = y0; y < y1; ++y) {
		for (int x = x0; x < x1; ++x) {
			CellStruct const cell = At(x, y);
			if (!RMG::IsInsideMap(cell)) { // 0x5AC230
				continue;
			}
			RMG::SetRegion(cell, region); // 0x58D070
			CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
			int const level = self != nullptr ? self->Level : RMG::FindRegion(region)->Level; // 0x5943E0; +0x10
			target->Level = static_cast<char>(level); // +0x11B
		}
	}
}

// A cell of a slope across the ramp: the level `delta` + `level` - 4,
// the slope and its ramp tile.
void SlopeCell(CellStruct const & cell, int delta, unsigned char slope, int level)
{
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	target->Level = static_cast<char>(delta + level - 4); // +0x11B
	target->SlopeIndex = slope; // +0x11C
	target->SubTileIndex = 0; // +0x11A
	target->IsoTileTypeIndex = IsometricTileTypeClass::RampBase + slope - 1; // 0xABC1D8; +0x38
}

// A cell of the ramp itself: the grid record joins `region` (the placer's
// rectangle test keeps the cell inside the grid), the cell gets `slope`,
// `level` and the ramp tile RampBase + `tile`.
void RampCell(CellStruct const & cell, int region, int level, unsigned char slope, int tile)
{
	if (RMG::Cells != nullptr) { // 0xABED10
		RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X].MapRegionIndex = region; // 0x89C2DC; +0x38
	}
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	target->SlopeIndex = slope; // +0x11C
	target->Level = static_cast<char>(level); // +0x11B
	target->IsoTileTypeIndex = IsometricTileTypeClass::RampBase + tile; // 0xABC1D8; +0x38
	target->SubTileIndex = 0; // +0x11A
}

// A ramp cell of a corner placer: the grid record is left alone.
void RampCell0(CellStruct const & cell, int level, unsigned char slope, int tile)
{
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	target->SlopeIndex = slope; // +0x11C
	target->Level = static_cast<char>(level); // +0x11B
	target->IsoTileTypeIndex = IsometricTileTypeClass::RampBase + tile; // 0xABC1D8; +0x38
	target->SubTileIndex = 0; // +0x11A
}

// The level steps of a slope's five cells (0x82AF3C, 0x82AF78, 0x82AFB4,
// 0x82AFF0: all the same) and the slopes of each straight placer, the
// row picked by the way the two ends are offset.
int const SlopeLevels[5] = {3, 2, 1, 0, 0};
unsigned char const SouthSlopes[2][5] = {{11, 15, 15, 15, 7}, {12, 16, 16, 16, 8}}; // 0x82AF50
unsigned char const EastSlopes[2][5] = {{10, 14, 14, 14, 6}, {11, 15, 15, 15, 7}};  // 0x82AF8C
unsigned char const NorthSlopes[2][5] = {{10, 14, 14, 14, 6}, {9, 13, 13, 13, 5}};  // 0x82AFC8
unsigned char const WestSlopes[2][5] = {{9, 13, 13, 13, 5}, {12, 16, 16, 16, 8}};   // 0x82B004

} // namespace

// gamemd 0x5910F0 MapRegionClass::RampSouth(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampSouth(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` west, `to` east; the ramp goes down to the south.
	short const top = from->Y < to->Y ? from->Y : to->Y;
	short const bottom = from->Y <= to->Y ? to->Y : from->Y;
	RectangleStruct rect{from->X - 5, top - 3, (to->X - from->X) + 9, (bottom - top) + 11};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	int const dy = to->Y - from->Y;
	int const rise = std::abs(dy);
	if ((to->X - from->X) - 5 < rise) {
		return false;
	}
	int const half = ((to->X - from->X) + 1) / 2 + 3;
	int const end = rect.Y + rect.Height + 2;
	Claim(rect.X, rect.X + 2 + half, from->Y + 1, end, other, nullptr);
	Claim(to->X - half + 3, to->X + 5, to->Y + 1, end, other, nullptr);
	Claim(rect.X + 4, rect.X + 2 + half, rect.Y + 2, from->Y + 1, ArrayIndex, this);
	Claim(to->X - half + 2, to->X + 1, rect.Y + 2, to->Y + 1, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces, *from, other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 1, At(to->X - 2, to->Y), other, Level);
	CellStruct flat{0, 0};
	if (dy != 0) {
		// The slope across the ramp at its west end (1) or east end (0).
		int const pick = MapSeed_RandomRanged(0, 1); // in line: 2 / (2^32 - 1), 0x7ED8B0
		int const row = dy > 0 ? 1 : 0;
		short slopeX = 0;
		short const slopeY = static_cast<short>(dy >= 0 ? 0 : -1);
		if (pick == 1) {
			flat = At(rise, dy);
		} else {
			slopeX = static_cast<short>(to->X - rise - from->X - 5);
		}
		for (int i = 0; i < rise; ++i) {
			int const shift = row != 0 ? i : -i;
			for (int k = 0; k < 5; ++k) {
				SlopeCell(At(from->X + 3 + i + slopeX, from->Y + k + slopeY + shift), SlopeLevels[k], SouthSlopes[row][k], Level);
			}
		}
	}
	for (int i = 0; i < (to->X - from->X) - rise - 5; ++i) {
		for (int j = 0; j < 4; ++j) {
			RampCell(At(from->X + 3 + i + flat.X, from->Y + j + flat.Y), other, Level - j - 1, 4, 3);
		}
	}
	return true;
}

// gamemd 0x591740 MapRegionClass::RampEast(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampEast(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` south, `to` north; the ramp goes down to the east.
	short const left = to->X <= from->X ? to->X : from->X;
	short const right = from->X <= to->X ? to->X : from->X;
	RectangleStruct rect{left - 3, to->Y - 4, (right - left) + 11, (from->Y - to->Y) + 9};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	int const dx = to->X - from->X;
	int const rise = std::abs(dx);
	int const length = from->Y - to->Y;
	if (length - 5 < rise) {
		return false;
	}
	int const half = (length + 1) / 2;
	Claim(from->X + 1, from->X + 8, from->Y - half, from->Y + 5, other, nullptr);
	Claim(to->X + 1, to->X + 8, rect.Y, rect.Y + half + 4, other, nullptr);
	Claim(rect.X + 2, from->X + 1, from->Y - half, from->Y + 1, ArrayIndex, this);
	Claim(rect.X + 2, to->X + 1, to->Y, to->Y + half, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 2, At(from->X, from->Y - 2), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 3, *to, other, Level);
	CellStruct flat{0, 0};
	if (dx != 0) {
		int const pick = MapSeed_RandomRanged(0, 1); // in line
		int const row = dx > 0 ? 1 : 0;
		short const slopeX = static_cast<short>(dx >= 0 ? 0 : -1);
		short slopeY = 0;
		if (pick == 1) {
			flat = At(dx, -rise);
		} else {
			slopeY = static_cast<short>(-((from->Y - rise - to->Y) - 5));
		}
		for (int i = 0; i < rise; ++i) {
			int const shift = row != 0 ? i : -i;
			for (int k = 0; k < 5; ++k) {
				SlopeCell(At(from->X + k + slopeX + shift, from->Y - 3 - i + slopeY), SlopeLevels[k], EastSlopes[row][k], Level);
			}
		}
	}
	for (int i = 0; i < (from->Y - to->Y) - rise - 5; ++i) {
		for (int j = 0; j < 4; ++j) {
			RampCell(At(flat.X + from->X + j, from->Y - 3 - i + flat.Y), other, Level - j - 1, 3, 2);
		}
	}
	return true;
}

// gamemd 0x591D80 MapRegionClass::RampNorth(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampNorth(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` east, `to` west; the ramp goes down to the north.
	short const top = from->Y < to->Y ? from->Y : to->Y;
	short const bottom = from->Y <= to->Y ? to->Y : from->Y;
	RectangleStruct rect{to->X - 4, top - 7, (from->X - to->X) + 8, (bottom - top) + 11};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	int const dy = to->Y - from->Y;
	int const rise = std::abs(dy);
	if ((from->X - to->X) - 5 < rise) {
		return false;
	}
	int const half = ((from->X - to->X) + 1) / 2 + 3;
	int const end = rect.Height - 2 + rect.Y;
	Claim(rect.X, rect.X + 2 + half, rect.Y, to->Y, other, nullptr);
	Claim(from->X - half + 2, from->X + 5, rect.Y, from->Y, other, nullptr);
	Claim(to->X, to->X - 2 + half, to->Y, end, ArrayIndex, this);
	Claim(from->X - half + 2, from->X + 1, from->Y, end, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 4, At(to->X, to->Y - 3), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 5, At(from->X - 2, from->Y - 3), other, Level);
	RMG::PlaceTile(pieces + 6, At(from->X - 1, from->Y - 1), other, Level);
	CellStruct flat{0, 0};
	if (dy != 0) {
		int const pick = MapSeed_RandomRanged(0, 1); // in line
		int const row = dy > 0 ? 1 : 0;
		short slopeX = 0;
		short const slopeY = static_cast<short>(dy < 0 ? 1 : 0);
		if (pick == 1) {
			flat = At(rise, -dy);
		} else {
			slopeX = static_cast<short>(from->X - rise - to->X - 5);
		}
		for (int i = 0; i < rise; ++i) {
			int const shift = row != 0 ? -i : i;
			for (int k = 0; k < 5; ++k) {
				SlopeCell(At(to->X + 3 + i + slopeX, to->Y - k + slopeY + shift), SlopeLevels[k], NorthSlopes[row][k], Level);
			}
		}
	}
	for (int i = 0; i < (from->X - to->X) - rise - 5; ++i) {
		for (int j = 0; j < 4; ++j) {
			RampCell(At(to->X + 3 + i + flat.X, to->Y - j + flat.Y), other, Level - j - 1, 2, 1);
		}
	}
	return true;
}

// gamemd 0x592440 MapRegionClass::RampWest(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampWest(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` north, `to` south; the ramp goes down to the west.
	short const left = to->X <= from->X ? to->X : from->X;
	short const right = from->X <= to->X ? to->X : from->X;
	RectangleStruct rect{left - 7, from->Y - 4, (right - left) + 11, (to->Y - from->Y) + 9};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	int const dx = to->X - from->X;
	int const rise = std::abs(dx);
	if ((to->Y - from->Y) - 5 < rise) {
		return false;
	}
	int const half = ((to->Y - from->Y) + 1) / 2;
	int const lower = to->Y - half + 1;
	int const end = rect.Width - 1 + rect.X;
	Claim(rect.X, from->X, rect.Y, rect.Y + half + 4, other, nullptr);
	Claim(rect.X, to->X, lower, lower + half + 4, other, nullptr);
	Claim(from->X, end, from->Y, from->Y + half + 1, ArrayIndex, this);
	Claim(to->X, end, lower, lower + half, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 7, At(from->X - 3, from->Y), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 8, At(to->X - 3, to->Y - 2), other, Level);
	RMG::PlaceTile(pieces + 9, At(to->X - 1, to->Y - 1), other, Level);
	CellStruct flat{0, 0};
	if (dx != 0) {
		int const pick = MapSeed_RandomRanged(0, 1); // in line
		int const row = dx > 0 ? 1 : 0;
		short const slopeX = static_cast<short>(dx > 0 ? 1 : 0);
		short slopeY = 0;
		if (pick == 1) {
			flat = At(dx, rise);
		} else {
			slopeY = static_cast<short>((to->Y - rise - from->Y) - 5);
		}
		for (int i = 0; i < rise; ++i) {
			int const shift = row != 0 ? i : -i;
			for (int k = 0; k < 5; ++k) {
				SlopeCell(At(from->X - k + slopeX + shift, from->Y + 3 + i + slopeY), SlopeLevels[k], WestSlopes[row][k], Level);
			}
		}
	}
	for (int i = 0; i < (to->Y - from->Y) - rise - 5; ++i) {
		for (int j = 0; j < 4; ++j) {
			RampCell(At(from->X - j + flat.X, from->Y + 3 + i + flat.Y), other, Level - j - 1, 1, 0);
		}
	}
	return true;
}

// gamemd 0x592AF0 MapRegionClass::RampSouthEast(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampSouthEast(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` south west, `to` north east: the ramp goes down to the south
	// and the east round the corner. No caller (PlaceRamp calls
	// RampNorthEast with these ends).
	int const wide = to->X - from->X;
	int const tall = from->Y - to->Y;
	if (wide < 3 || tall < 3) {
		return false;
	}
	RectangleStruct rect{from->X - 2, to->Y - 2, wide + 10, tall + 10};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	// The first three claims write the grid record in line (the same as
	// RMG::SetRegion, 0x58D070, which the last two call).
	Claim(rect.X, rect.X + rect.Width, from->Y + 1, from->Y + 8, other, nullptr);
	Claim(to->X + 1, to->X + 8, rect.Y, rect.Y + rect.Height, other, nullptr);
	Claim(from->X, from->X + 1, from->Y - 1, from->Y + 1, ArrayIndex, this);
	// Quirk kept: the north-east end's two cells are taken on the row
	// to->X, not to->Y (movsx esi, [to+0]).
	Claim(to->X - 1, to->X + 1, to->X, to->X + 1, ArrayIndex, this);
	Claim(from->X + 1, to->X, to->Y + 1, from->Y, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces, *from, other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 3, *to, other, Level);
	for (int j = 0; j < 4; ++j) {
		RampCell0(At(to->X + j, from->Y + j), Level - j - 1, 7, 6);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (to->X - from->X) - 3 + j; ++i) {
			RampCell0(At(from->X + 3 + i, from->Y + j), Level - j - 1, 4, 3);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (from->Y - to->Y) - 3 + j; ++i) {
			RampCell0(At(to->X + j, to->Y + 3 + i), Level - j - 1, 3, 2);
		}
	}
	return true;
}

// gamemd 0x593030 MapRegionClass::RampNorthEast(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampNorthEast(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` south east, `to` north west: the ramp goes down to the north
	// and the east round the corner.
	int const wide = from->X - to->X;
	int const tall = from->Y - to->Y;
	if (wide < 3 || tall < 3) {
		return false;
	}
	RectangleStruct rect{to->X - 2, to->Y - 7, wide + 10, tall + 10};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	Claim(rect.X, rect.X + rect.Width, rect.Y, rect.Y + 7, other, nullptr);
	Claim(from->X + 1, from->X + 8, rect.Y, rect.Y + rect.Height, other, nullptr);
	Claim(to->X, to->X + 1, to->Y, to->Y + 2, ArrayIndex, this);
	Claim(from->X - 1, from->X + 1, from->Y, from->Y + 1, ArrayIndex, this);
	Claim(to->X + 1, from->X, to->Y + 1, from->Y, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 2, At(from->X, from->Y - 2), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 4, At(to->X, to->Y - 3), other, Level);
	for (int j = 0; j < 4; ++j) {
		RampCell0(At(from->X + j, to->Y - j), Level - j - 1, 6, 5);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (from->Y - to->Y) - 3 + j; ++i) {
			RampCell0(At(from->X + j, from->Y - i - 3), Level - j - 1, 3, 2);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (from->X - to->X) - 3 + j; ++i) {
			RampCell0(At(to->X + 3 + i, to->Y - j), Level - j - 1, 2, 1);
		}
	}
	return true;
}

// gamemd 0x593550 MapRegionClass::RampNorthWest(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampNorthWest(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` north east, `to` south west: down to the north and the west.
	int const wide = from->X - to->X;
	int const tall = to->Y - from->Y;
	if (wide < 3 || tall < 3) {
		return false;
	}
	RectangleStruct rect{to->X - 7, from->Y - 7, wide + 10, tall + 10};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	Claim(rect.X, rect.X + rect.Width, rect.Y, rect.Y + 7, other, nullptr);
	Claim(rect.X, rect.X + 7, rect.Y, rect.Y + rect.Height, other, nullptr);
	Claim(from->X, from->X + 1, from->Y, from->Y + 2, ArrayIndex, this);
	Claim(to->X, to->X + 2, to->Y, to->Y + 1, ArrayIndex, this);
	Claim(to->X + 1, from->X, from->Y + 1, to->Y, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 5, At(from->X - 2, from->Y - 3), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 6, At(from->X - 1, from->Y - 1), other, Level);
	RMG::PlaceTile(pieces + 8, At(to->X - 3, to->Y - 2), other, Level);
	RMG::PlaceTile(pieces + 9, At(to->X - 1, to->Y - 1), other, Level);
	for (int j = 0; j < 4; ++j) {
		RampCell0(At(to->X - j, from->Y - j), Level - j - 1, 5, 4);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (from->X - to->X) - 3 + j; ++i) {
			RampCell0(At(from->X - i - 3, from->Y - j), Level - j - 1, 2, 1);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (to->Y - from->Y) - 3 + j; ++i) {
			RampCell0(At(to->X - j, to->Y - i - 3), Level - j - 1, 1, 0);
		}
	}
	return true;
}

// gamemd 0x593AF0 MapRegionClass::RampSouthWest(CellStruct const *, CellStruct const *, int) (?)
bool MapRegionClass::RampSouthWest(CellStruct const * from, CellStruct const * to, int other)
{
	// `from` north west, `to` south east: down to the west and the south.
	int const wide = to->X - from->X;
	int const tall = to->Y - from->Y;
	if (wide < 3 || tall < 3) {
		return false;
	}
	RectangleStruct rect{from->X - 7, from->Y - 4, wide + 10, tall + 10};
	if (!CanTakeRect(&rect, other)) { // 0x594010
		return false;
	}
	Claim(rect.X, rect.X + 7, rect.Y, rect.Y + rect.Height, other, nullptr);
	Claim(rect.X, rect.X + rect.Width, to->Y + 1, to->Y + 8, other, nullptr);
	Claim(from->X, from->X + 2, from->Y, from->Y + 1, ArrayIndex, this);
	Claim(to->X, to->X + 1, to->Y - 1, to->Y + 1, ArrayIndex, this);
	Claim(from->X + 1, to->X, from->Y + 1, to->Y, ArrayIndex, this);
	int const pieces = IsometricTileTypeClass::SlopeSetPieces; // 0xABC1F8
	RMG::PlaceTile(pieces + 7, At(from->X - 3, from->Y), other, Level); // 0x5A6C10
	RMG::PlaceTile(pieces + 1, At(to->X - 2, to->Y), other, Level);
	for (int j = 0; j < 4; ++j) {
		RampCell0(At(from->X - j, to->Y + j), Level - j - 1, 8, 7);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (to->Y - from->Y) - 3 + j; ++i) {
			RampCell0(At(from->X - j, from->Y + 3 + i), Level - j - 1, 1, 0);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < (to->X - from->X) - 3 + j; ++i) {
			RampCell0(At(to->X - i - 3, to->Y + j), Level - j - 1, 4, 3);
		}
	}
	return true;
}

// gamemd 0x590970 MapRegionClass::PlaceRamp(CellStruct const *, int, float) (?)
bool MapRegionClass::PlaceRamp(CellStruct const * cell, int other, float fraction)
{
	bool ok = true;
	unsigned const mask = RampMask(cell, &ok, other, fraction); // 0x590FD0
	if (!ok || mask == 0xFF) {
		return false;
	}
	short const x = cell->X;
	short const y = cell->Y;
	bool placed = false;
	// The corners: this region on two sides, not on the three opposite.
	if ((mask & 0x82) == 0x82 && (mask & 0x38) == 0) {
		CellStruct const from = At(x - 1, (mask & 0x40) != 0 ? y - 4 : y - 5);
		CellStruct const to = At((mask & 0x04) != 0 ? x + 4 : x + 5, y + 1);
		placed = RampSouthWest(&from, &to, other); // 0x593AF0
	}
	if (!placed && (mask & 0x0A) == 0x0A && (mask & 0x11) == 0) {
		CellStruct const from = At((mask & 0x01) != 0 ? x + 4 : x + 5, y - 1);
		CellStruct const to = At(x - 1, (mask & 0x10) != 0 ? y + 4 : y + 5);
		placed = RampNorthWest(&from, &to, other); // 0x593550
	}
	if (!placed && (mask & 0x28) == 0x28 && (mask & 0x83) == 0) {
		CellStruct const from = At(x + 1, (mask & 0x04) != 0 ? y + 4 : y + 5);
		CellStruct const to = At((mask & 0x40) != 0 ? x - 6 : x - 5, y - 1);
		placed = RampNorthEast(&from, &to, other); // 0x593030
	}
	if (!placed && (mask & 0xA0) == 0xA0 && (mask & 0x0E) == 0) {
		// The original calls the north-east placer here too; its ends (the
		// west one first) never fit it, so this case never lays a ramp.
		CellStruct const from = At((mask & 0x10) != 0 ? x - 4 : x - 5, y + 1);
		CellStruct const to = At(x + 1, (mask & 0x01) != 0 ? y - 4 : y - 5);
		placed = RampNorthEast(&from, &to, other); // 0x593030
	}
	// The straight ramps, each end moved by a draw (in line: 0 .. 1).
	if (!placed && (mask & 0x70) == 0 && (mask & 0x88) != 0) {
		int fromY = y - 4;
		int toY = y + 4;
		if ((mask & 0x80) != 0) {
			fromY = y - 3;
			toY = y + 5;
		}
		if ((mask & 0x08) != 0) {
			--toY;
			--fromY;
		}
		int const fromX = x - 1 + MapSeed_RandomRanged(0, 1);
		int const toX = x - 1 + MapSeed_RandomRanged(0, 1);
		CellStruct const from = At(fromX, fromY);
		CellStruct const to = At(toX, toY);
		placed = RampWest(&from, &to, other); // 0x592440
	}
	if (!placed && (mask & 0x07) == 0 && (mask & 0x88) != 0) {
		int fromY = y + 4;
		int toY = y - 4;
		if ((mask & 0x80) != 0) {
			toY = y - 3;
			fromY = y + 5;
		}
		if ((mask & 0x08) != 0) {
			--fromY;
			--toY;
		}
		int const fromX = x + 1 + MapSeed_RandomRanged(0, 1) - 1;
		int const toX = x + 1 + MapSeed_RandomRanged(0, 1) - 1;
		CellStruct const from = At(fromX, fromY);
		CellStruct const to = At(toX, toY);
		placed = RampEast(&from, &to, other); // 0x591740
	}
	if (!placed && (mask & 0xC1) == 0 && (mask & 0x22) != 0) {
		int fromX = x + 4;
		int toX = x - 4;
		if ((mask & 0x20) != 0) {
			toX = x - 3;
			fromX = x + 5;
		}
		if ((mask & 0x02) != 0) {
			--fromX;
			--toX;
		}
		int const fromY = y - 1 + MapSeed_RandomRanged(0, 1);
		int const toY = y - 1 + MapSeed_RandomRanged(0, 1);
		CellStruct const from = At(fromX, fromY);
		CellStruct const to = At(toX, toY);
		placed = RampNorth(&from, &to, other); // 0x591D80
	}
	if (!placed && (mask & 0x1C) == 0 && (mask & 0x22) != 0) {
		int fromX = x - 4;
		int toX = x + 4;
		if ((mask & 0x20) != 0) {
			fromX = x - 3;
			toX = x + 5;
		}
		if ((mask & 0x02) != 0) {
			--toX;
			--fromX;
		}
		int const fromY = y + 1 + MapSeed_RandomRanged(0, 1) - 1;
		int const toY = y + 1 + MapSeed_RandomRanged(0, 1) - 1;
		CellStruct const from = At(fromX, fromY);
		CellStruct const to = At(toX, toY);
		placed = RampSouth(&from, &to, other); // 0x5910F0
	}
	if (placed || !(fraction > 0.5f)) { // 0x7E5168
		return placed;
	}
	// The four straight ramps through `cell`, the first that fits. The
	// north ramp is tested by the south bit (8), as in the original.
	if ((mask & 0x08) == 0) {
		CellStruct const from = At(x - 4, y + 1);
		CellStruct const to = At(x + 4, y + 1);
		if (RampSouth(&from, &to, other)) {
			return true;
		}
	}
	if ((mask & 0x02) == 0) {
		CellStruct const from = At(x + 1, y + 4);
		CellStruct const to = At(x + 1, y - 4);
		if (RampEast(&from, &to, other)) {
			return true;
		}
	}
	if ((mask & 0x08) == 0) {
		CellStruct const from = At(x + 4, y - 1);
		CellStruct const to = At(x - 4, y - 1);
		if (RampNorth(&from, &to, other)) {
			return true;
		}
	}
	if ((mask & 0x20) == 0) {
		CellStruct const from = At(x - 1, y - 4);
		CellStruct const to = At(x - 1, y + 4);
		return RampWest(&from, &to, other);
	}
	return false;
}
