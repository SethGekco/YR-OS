#include "mapseed/rmgroads.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"

// The generator's paving and road-piece checks (wave 22b, middle range),
// written from the pseudocode and, where it lost arguments (the fastcall
// helpers, 0x5A7070, 0x5A6D80, 0x5A8F00, 0x5A78D0), the disassembly.

namespace {

// IsInsideMap's test on the two words (inlined everywhere here).
bool Inside(int x, int y)
{
	return x + y > RMG::MapWidth && x - y < RMG::MapWidth && y - x < RMG::MapWidth // 0xABED04
		&& x + y <= RMG::MapLimit; // 0xABED08
}

// The rectangle's four corners, as 16-bit words sign extended (the test
// CanPaveRect opens with).
bool CornersInside(RectangleStruct const * rect)
{
	short const left = static_cast<short>(rect->X);
	short const top = static_cast<short>(rect->Y);
	short const right = static_cast<short>(rect->X - 1 + rect->Width);
	short const bottom = static_cast<short>(rect->Height - 1 + rect->Y);
	return Inside(left, top) && Inside(right, top) && Inside(left, bottom) && Inside(right, bottom);
}

// A cell plus a FacingType's offset (0x89F688), word by word.
CellStruct Step(CellStruct const & cell, int direction)
{
	CellStruct const & offset = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
	return CellStruct{static_cast<short>(cell.X + offset.X), static_cast<short>(cell.Y + offset.Y)};
}

// The strip PaveReach and PaveStart test across their walk: 1 x 9 from
// three cells above going east (2), else 9 x 1 from three cells left.
RectangleStruct Strip(CellStruct const & cell, int direction)
{
	if (direction == 2) {
		return RectangleStruct{cell.X, cell.Y - 3, 1, 3 + 6};
	}
	return RectangleStruct{cell.X - 3, cell.Y, 3 + 6, 1};
}

} // namespace

// gamemd 0x5A3A60 RMG::SetCellWeights() (?)
void RMG::SetCellWeights()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		CellStruct const at = cell->MapCoords; // +0x24
		RMGCellDataStruct & record = Cells[at.Y * AStarClass::MapCellDimension + at.X]; // 0xABED10; 0x89C2DC
		record.unknown_28 = 0.005; // 0x7ED7F0
		record.unknown_20 = 0.001; // 0x7ED7F8
	}
}

// gamemd 0x5A6BA0 RMG::NoCliffsNear(CellStruct const *) (?)
bool RMG::NoCliffsNear(CellStruct const * cell)
{
	int const x0 = cell->X;
	int const y0 = cell->Y;
	for (int x = x0 - 7; x < x0 + 7; ++x) {
		for (int y = y0 - 7; y < y0 + 7; ++y) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if (MapClass::Instance.GetCellAt(at)->Tile_Is_Cliff()) { // 0x5657A0, 0x4863D0
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5A7E90 RMG::ClearTile(int, CellStruct const &) (?)
void RMG::ClearTile(int tileIndex, CellStruct const & origin)
{
	IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[tileIndex]; // 0xA8ED2C
	IsoTileFile const * const file = type->GetTileFile(); // slot 39 (+0x9C)
	if (file == nullptr) {
		return;
	}
	for (int y = 0; y < type->CellsDown; ++y) { // +0x2E8
		for (int x = 0; x < type->CellsAcross; ++x) { // +0x2E4
			CellStruct const at{static_cast<short>(origin.X + x), static_cast<short>(origin.Y + y)};
			if (!Inside(at.X, at.Y)) {
				continue;
			}
			CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			if (file->Cell(type->CellsAcross * y + x) == nullptr) {
				continue;
			}
			cell->IsoTileTypeIndex = 0xFFFF; // +0x38
			cell->SubTileIndex = 0;          // +0x11A
		}
	}
}

// gamemd 0x5A7D00 RMG::TileFits(int, CellStruct const &, bool, bool) (?)
bool RMG::TileFits(int tileIndex, CellStruct const & origin, bool unmarked, bool inside)
{
	IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[tileIndex]; // 0xA8ED2C
	IsoTileFile const * const file = type->GetTileFile(); // slot 39 (+0x9C)
	if (file == nullptr) {
		return true;
	}
	for (int y = 0; y < type->CellsDown; ++y) { // +0x2E8
		for (int x = 0; x < type->CellsAcross; ++x) { // +0x2E4
			CellStruct const at{static_cast<short>(origin.X + x), static_cast<short>(origin.Y + y)};
			if (!Inside(at.X, at.Y)) {
				if (inside) {
					return false;
				}
				continue;
			}
			CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			IsoTileCellImage const * const picture = file->Cell(type->CellsAcross * y + x);
			if (picture == nullptr) {
				continue;
			}
			if (!cell->Tile_Is_Blank() && !cell->Tile_Is_Ramp()) { // 0x486380, 0x4863A0
				return false;
			}
			// The cell's slope zero extended against the picture's ramp
			// kind sign extended.
			if (static_cast<int>(cell->SlopeIndex) != static_cast<int>(picture->RampKind)) { // +0x11C; +0x2A
				return false;
			}
			if (unmarked && Cells[at.Y * AStarClass::MapCellDimension + at.X].unknown_bool_46) { // 0xABED10; +0x46
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5A7B40 RMG::IsPaved(RectangleStruct const *) (?)
bool RMG::IsPaved(RectangleStruct const * rect)
{
	if (!CornersInside(rect)) {
		return false;
	}
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) { // read again each row
		for (int x = rect->X; x < rect->Width + rect->X; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			int const tile = cell->IsoTileTypeIndex; // +0x38
			int const miscPave = IsometricTileTypeClass::MiscPaveTile; // 0xAA10A4
			if (!cell->Tile_Is_Pave() && (tile < miscPave || tile > miscPave + 7)) { // 0x486670
				return false;
			}
			if (cell->FirstObject != nullptr) { // +0xE4
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5A76E0 RMG::IsRoadSquare(RectangleStruct const *) (?)
bool RMG::IsRoadSquare(RectangleStruct const * rect)
{
	if (!CornersInside(rect)) {
		return false;
	}
	int const roads = IsometricTileTypeClass::PavedRoads; // 0xABBEC8
	for (int y = rect->Y; y < rect->Y + 3; ++y) {
		for (int x = rect->X; x < rect->X + 3; ++x) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			int const tile = cell->IsoTileTypeIndex; // +0x38
			if ((tile < roads || tile > roads + 1) && !cell->Tile_Is_Median()) { // 0x486730
				return false;
			}
		}
	}
	// The row below; its cells are not tested for being inside.
	for (int x = rect->X; x < rect->X + 3; ++x) {
		CellStruct const at{static_cast<short>(x), static_cast<short>(static_cast<short>(rect->Y) + 3)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
		if (!cell->Tile_Is_Pave() && !cell->Tile_Is_Blank() && !cell->Tile_Is_MiscPave()) { // 0x486670, 0x486380, 0x486650
			return false;
		}
	}
	return true;
}

// gamemd 0x5A7070 RMG::PaveReach(CellStruct *, CellStruct const *, RectangleStruct const *, int) (?)
CellStruct * RMG::PaveReach(CellStruct * result, CellStruct const * from, RectangleStruct const * rect, int direction)
{
	bool const south = direction == 4;
	CellStruct cell = *from;
	// The walk tests only the right and bottom edges (plus one).
	while (cell.X < rect->Width + 1 + rect->X && cell.Y < rect->Height + 1 + rect->Y) {
		RectangleStruct const strip = Strip(cell, direction);
		if (!CanPaveRect(&strip, south, south)) { // 0x5A7250
			break;
		}
		cell = Step(cell, direction);
	}
	// One step back, then up to three more when the walk went past six.
	int const back = (direction - 4) & 7;
	cell = Step(cell, back);
	int span = cell.X - from->X;
	if (span <= cell.Y - from->Y) {
		span = cell.Y - from->Y;
	}
	if (span > 6) {
		int count = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3); // 4 / (2^32 - 1), 0x7EDA38
		for (; count > 0; --count) {
			cell = Step(cell, back);
		}
	}
	*result = cell;
	return result;
}

// gamemd 0x5A6D80 RMG::PaveStart(CellStruct *, CellStruct const *, RectangleStruct const *, int) (?)
CellStruct * RMG::PaveStart(CellStruct * result, CellStruct const * from, RectangleStruct const * rect, int direction)
{
	bool const south = direction == 4;
	CellStruct cell = *from;
	// To the first PaveTile cell.
	for (;;) {
		if (cell.X >= rect->Width + rect->X || cell.Y >= rect->Height + rect->Y) {
			*result = CellStruct{0, 0};
			return result;
		}
		if (MapClass::Instance.GetCellAt(cell)->IsoTileTypeIndex == IsometricTileTypeClass::PaveTile) { // 0x5657A0; +0x38; 0xABC2B0
			break;
		}
		cell = Step(cell, direction);
	}
	// On to the first cell whose strip can be paved.
	for (;;) {
		if (cell.X >= rect->Width + rect->X || cell.Y >= rect->Height + rect->Y) {
			*result = CellStruct{0, 0};
			return result;
		}
		RectangleStruct const strip = Strip(cell, direction);
		if (CanPaveRect(&strip, south, south)) { // 0x5A7250
			break;
		}
		cell = Step(cell, direction);
	}
	int span = cell.X - from->X;
	if (span < cell.Y - from->Y) {
		span = cell.Y - from->Y;
	}
	if (span > 0) {
		// A draw in [0, span], then that many steps on while the strip
		// ahead can be paved without roads.
		int count = MapSeed_DrawIndex(span + 1); // 0x7ED898
		for (; count > 0; --count) {
			CellStruct const next = Step(cell, (direction - 4) & 7);
			RectangleStruct const strip = Strip(next, direction);
			if (!CanPaveRect(&strip, false, false)) { // 0x5A7250
				break;
			}
			cell = next;
		}
	}
	*result = cell;
	return result;
}

// gamemd 0x5A8F00 RMG::FindRoadPiece(int, CellStruct const &, int, int *, CellStruct *, int *) (?)
bool RMG::FindRoadPiece(int side, CellStruct const & cell, int maxJoints, int * tileIndex, CellStruct * origin,
	int * joint)
{
	int joints = 1;
	if (maxJoints > 1) {
		double const most = static_cast<double>(maxJoints);
		double scale = 0.5; // the deviate's spread
		double base = 2.0;  // and centre
		if (1.5 > most) { // 0x7E48F0; never, maxJoints being 2 or more
			scale = FPU::Chop_Multiply(FPU::Chop_Subtract(most, 2.0), 0.5); // 0x7E1708, 0x7E1738
			base = FPU::Chop_Add(scale, 2.0);
		}
		double value;
		do {
			value = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), scale), base); // 0xABDFB8; 0x5980C0
		} while (value < 2.0 || value > most);
		joints = FPU::Ftol(value); // 0x7C5F00
	}
	int const first = joints;
	for (;;) {
		int count;
		int const * const list = PieceList(side, joints, &count); // 0x82B530 + 4 * (side * 4 + joints)
		int start;
		// For two joints a draw first: below 0.7, the list from its
		// eighth piece on.
		if (joints == 2 && FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
							   2.3283064370807974e-10) < 0.7) { // 0xABE890; 0x65C780; 0x7ED898; 0x7ED838
			// Seven pieces on: a draw over the rest.
			double const rest = static_cast<double>(static_cast<unsigned>(count - 7));
			do {
				double const again = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random()));
				start = FPU::Ftol(FPU::Chop_Add(
					FPU::Chop_Multiply(FPU::Chop_Multiply(again, rest), 2.3283064370807974e-10), 7.0)); // 0x7E7FB0
			} while (static_cast<unsigned>(start) > static_cast<unsigned>(count - 1));
		} else {
			start = MapSeed_DrawIndex(count);
		}
		for (int i = 0; i < count; ++i) {
			RMGRoadPiece const & piece = DirtRoadPieces[list[(start + i) % count]]; // 0xABE370
			int j = 0;
			while (j < piece.Count && piece.Joints[j].Side != side) {
				++j;
			}
			CellStruct const & offset = piece.Joints[j].Offset;
			CellStruct const at{static_cast<short>(cell.X - offset.X), static_cast<short>(cell.Y - offset.Y)};
			if (TileFits(piece.TileIndex, at, true, true)) { // 0x5A7D00
				*tileIndex = piece.TileIndex;
				*origin = at;
				*joint = j;
				return true;
			}
		}
		joints = (joints + 1) % (maxJoints + 1);
		if (joints == 0) {
			joints = 1;
		}
		if (joints == first) {
			*tileIndex = 0xFFFF;
			*origin = CellStruct{0, 0};
			*joint = -1;
			return false;
		}
	}
}

// gamemd 0x5A78D0 RMG::LayMiscPave(DynamicVectorClass<CellStruct> const &) (?)
void RMG::LayMiscPave(DynamicVectorClass<CellStruct> const & cells)
{
	// Widths and heights, the larger first.
	static int const sizes[5][2] = {{6, 4}, {4, 6}, {4, 4}, {4, 2}, {2, 4}};
	int const most = cells.Count / 50; // +0x10
	int const tries = most * 10;
	int laid = 0;
	for (int t = 0; t < tries; ++t) {
		if (laid >= most) {
			return;
		}
		CellStruct const at = cells.Items[MapSeed_DrawIndex(cells.Count)]; // +0x04; 0x7ED898
		RectangleStruct square{at.X, at.Y, 0, 0};
		bool found = false;
		for (int i = 0; i < 5 && !found; ++i) {
			square.Width = sizes[i][0];
			square.Height = sizes[i][1];
			if (IsPaved(&square)) { // 0x5A7B40
				found = true;
			}
		}
		if (!found) {
			continue;
		}
		int const tile = IsometricTileTypeClass::MiscPaveTile + 8 // 0xAA10A4
			+ MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5); // 6 / (2^32 - 1), 0x7EDA40
		for (int y = 0; y < square.Height / 2; ++y) {
			for (int x = 0; x < square.Width / 2; ++x) {
				CellStruct const origin{static_cast<short>(square.X + x * 2), static_cast<short>(square.Y + y * 2)};
				PlaceTile(tile, origin, -1, -1); // 0x5A6C10
			}
		}
		++laid;
	}
}
