#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "scenario/scenarioclass.h"

RMGCellDataStruct * RMG::Cells = nullptr; // 0xABED10
int RMG::MapWidth = 0;                    // 0xABED04
int RMG::MapLimit = 0;                    // 0xABED08
int RMG::StartCount = 0;                  // 0xABED0C
CellStruct RMG::StartCells[9] = {};       // 0xABE304
int RMG::StartTiles[9][2] = {};           // 0xABE328
int RMG::TileLeft = 0;                    // 0xABDFD4
int RMG::TileTop = 0;                     // 0xABDFD0
int RMG::TileWidth = 0;                   // 0xABEC90
int RMG::TileHeight = 0;                  // 0xABECD0

namespace {

// The record index of a cell: Y * MapCellDimension + X, the words sign
// extended (movsx).
int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

// IsInsideMap's test on the two words, which PlaceTile has inlined.
bool Inside(int x, int y)
{
	return x + y > RMG::MapWidth && x - y < RMG::MapWidth && y - x < RMG::MapWidth // 0xABED04
		&& x + y <= RMG::MapLimit; // 0xABED08
}

} // namespace

// gamemd 0x58BDC0 RMGCellDataStruct::RMGCellDataStruct() (?)
RMGCellDataStruct::RMGCellDataStruct()
{
	for (int & value : unknown_08) {
		value = 0;
	}
	Coords = CellStruct{0, 0};
	MapRegionIndex = 0;
	unknown_3C = 0;
	unknown_40 = -1;
	unknown_bool_44 = false;
	unknown_bool_45 = false;
	unknown_bool_46 = false;
	unknown_bool_47 = false;
	unknown_bool_48 = false;
	unknown_bool_49 = false;
	unknown_bool_4A = true;
	unknown_bool_4B = false;
	// +0x04 and +0x4C are not written.
}

// gamemd 0x5AC230 RMG::IsInsideMap(CellStruct const &) (?)
bool RMG::IsInsideMap(CellStruct const & cell)
{
	return Inside(cell.X, cell.Y);
}

// gamemd 0x58C2A0 RMG::CellAt(CellStruct const &) (?)
RMGCellDataStruct * RMG::CellAt(CellStruct const & cell)
{
	return Cells + RecordIndex(cell); // 0xABED10; 0x50 bytes a record
}

// gamemd 0x58C2C0 RMG::CellAt(int) (?)
RMGCellDataStruct * RMG::CellAt(int index)
{
	return Cells + index; // 0xABED10
}

// gamemd 0x58D070 RMG::SetRegion(CellStruct const &, int) (?)
void RMG::SetRegion(CellStruct const & cell, int region)
{
	if (Cells != nullptr) {
		Cells[RecordIndex(cell)].MapRegionIndex = region; // +0x38
	}
}

// gamemd 0x58D0A0 RMG::Region(CellStruct const &) (?)
int RMG::Region(CellStruct const & cell)
{
	if (Cells == nullptr) {
		return -1;
	}
	return Cells[RecordIndex(cell)].MapRegionIndex; // +0x38
}

// gamemd 0x5A0090 RMG::SetRegion2(CellStruct const *, int) (?)
void RMG::SetRegion2(CellStruct const * cell, int region)
{
	if (Cells != nullptr) {
		Cells[RecordIndex(*cell)].MapRegionIndex = region; // +0x38
	}
}

// gamemd 0x5A00C0 RMG::Region2(CellStruct const *) (?)
int RMG::Region2(CellStruct const * cell)
{
	if (Cells == nullptr) {
		return -1;
	}
	return Cells[RecordIndex(*cell)].MapRegionIndex; // +0x38
}

// gamemd 0x58BC20 RMG::ClearStarts() (?)
void RMG::ClearStarts()
{
	StartCount = 0; // 0xABED0C
}

// gamemd 0x58B7D0 RMG::CountStarts() (?)
int RMG::CountStarts()
{
	return StartCount; // 0xABED0C
}

// gamemd 0x58BB00 RMG::StartTile(Point2D *, int) (?)
void RMG::StartTile(Point2D * tile, int index)
{
	if (index > -1 && index < StartCount) { // 0xABED0C
		tile->X = StartTiles[index][0]; // 0xABE328
		tile->Y = StartTiles[index][1]; // 0xABE32C
		return;
	}
	tile->X = 0;
	tile->Y = 0;
}

// gamemd 0x58BB30 RMG::StartsToScenario() (?)
void RMG::StartsToScenario()
{
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	if (scenario == nullptr) {
		return;
	}
	scenario->NumberStartingPoints = StartCount; // +0x113C; 0xABED0C
	for (int i = 0; i < scenario->NumberStartingPoints; ++i) { // the count read again each time
		StartTile(&scenario->StartingPoints[i], i); // inline; +0x1140
		scenario->HouseHomeCells[i] = StartCells[i]; // +0x11C0; 0xABE304
	}
	scenario->StartX = TileLeft;   // +0x112C; 0xABDFD4
	scenario->StartY = TileTop;    // +0x1130; 0xABDFD0
	scenario->Width = TileWidth;   // +0x1134; 0xABEC90
	scenario->Height = TileHeight; // +0x1138; 0xABECD0
}

// gamemd 0x5943E0 RMG::FindRegion(int) (?)
MapRegionClass * RMG::FindRegion(int index)
{
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) { // 0xABDFA0
		if (MapRegionClass::Array.Items[i]->ArrayIndex == index) { // 0xABDF94; +0x08
			return MapRegionClass::Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x5A6C10 RMG::PlaceTile(int, CellStruct const &, int, int) (?)
void RMG::PlaceTile(int tileIndex, CellStruct const & origin, int region, int level)
{
	IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[tileIndex]; // 0xA8ED2C
	IsoTileFile const * const file = type->GetTileFile(); // slot 39 (+0x9C)
	if (file == nullptr) {
		return;
	}
	for (int y = 0; y < type->CellsDown; ++y) { // +0x2E8
		for (int x = 0; x < type->CellsAcross; ++x) { // +0x2E4
			// The cell's words wrap at 16 bits; the test reads them sign
			// extended.
			CellStruct const at{static_cast<short>(origin.X + x), static_cast<short>(origin.Y + y)};
			if (!Inside(at.X, at.Y)) {
				continue;
			}
			CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			int const subTile = type->CellsAcross * y + x;
			IsoTileCellImage const * const picture = file->Cell(subTile);
			if (picture == nullptr) {
				continue;
			}
			cell->SubTileIndex = static_cast<char>(subTile);  // +0x11A
			cell->IsoTileTypeIndex = type->ArrayIndex;         // +0x38; +0x294
			if (level != -1) {
				// Byte arithmetic: the height (+0x28) plus the level's low
				// byte, less 4.
				cell->Level = static_cast<char>(picture->unknown_28 + static_cast<char>(level) - 4); // +0x11B
			}
			cell->SlopeIndex = static_cast<unsigned char>(picture->RampKind); // +0x11C; +0x2A
			if (Cells != nullptr) {
				Cells[RecordIndex(at)].MapRegionIndex = region; // 0xABED10; +0x38
			}
		}
	}
}

// gamemd 0x5A7250 RMG::CanPaveRect(RectangleStruct const *, bool, bool) (?)
bool RMG::CanPaveRect(RectangleStruct const * rect, bool roads, bool roadEnds)
{
	// The corners as 16-bit words, sign extended for the test.
	short const left = static_cast<short>(rect->X);
	short const top = static_cast<short>(rect->Y);
	short const right = static_cast<short>(rect->X - 1 + rect->Width);
	short const bottom = static_cast<short>(rect->Height - 1 + rect->Y);
	if (!Inside(left, top) || !Inside(right, top) || !Inside(left, bottom) || !Inside(right, bottom)) {
		return false;
	}
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) { // +0x04, +0x0C; read again each row
		for (int x = rect->X; x < rect->Width + rect->X; ++x) { // +0x00, +0x08
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			if (cell->Tile_Is_PavedRoad()) { // 0x4866D0
				if (!roads) {
					return false;
				}
			} else if (cell->Tile_Is_PavedRoadEnd()) { // 0x4866F0
				if (!roadEnds) {
					return false;
				}
			} else if (!cell->Tile_Is_Blank() && !cell->Tile_Is_MiscPave() && !cell->Tile_Is_Pave()) { // 0x486380, 0x486650, 0x486670
				return false;
			}
		}
	}
	return true;
}
