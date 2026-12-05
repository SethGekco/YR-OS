#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

RMGCellDataStruct * RMG::Cells = nullptr; // 0xABED10
int RMG::MapWidth = 0;                    // 0xABED04
CellStruct RMG::NoCell{0, 0};             // 0xABE300 (static initializer 0x58B6D0)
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
	// Twelve zero dwords in the original: the six doubles are 0.0.
	unknown_08 = 0.0;
	unknown_10 = 0.0;
	unknown_18 = 0.0;
	unknown_20 = 0.0;
	unknown_28 = 0.0;
	unknown_30 = 0.0;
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

// gamemd 0x5A0100 RMG::Set_Unknown_3C2(CellStruct const *, int) (?)
void RMG::Set_Unknown_3C2(CellStruct const * cell, int value)
{
	Cells[RecordIndex(*cell)].unknown_3C = value; // +0x3C; neither checked
}

// gamemd 0x5A0130 RMG::Get_Unknown_3C2(CellStruct const *) (?)
int RMG::Get_Unknown_3C2(CellStruct const * cell)
{
	return Cells[RecordIndex(*cell)].unknown_3C; // +0x3C; neither checked
}

// gamemd 0x5A1270 RMG::Clear_Unknown_3C_Of_Map() (?)
void RMG::Clear_Unknown_3C_Of_Map()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Cells[RecordIndex(cell->MapCoords)].unknown_3C = 0; // +0x24; 0xABED10, +0x3C
	}
}

// gamemd 0x5A12D0 RMG::Raise_Cells_Outside(char, int) (?)
void RMG::Raise_Cells_Outside(char amount, int region)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (Region(cell->MapCoords) != region) { // in line; +0x24, +0x38
			cell->Level = static_cast<char>(cell->Level + amount); // +0x11B
		}
	}
}

// gamemd 0x59E640 RMG::Set_Region_Level(int, char) (?)
void RMG::Set_Region_Level(int region, char level)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (Region(cell->MapCoords) == region) { // in line; +0x24, +0x38
			cell->Level = level; // +0x11B
		}
	}
}

// gamemd 0x59E6C0 RMG::Raise_Region(int, char) (?)
void RMG::Raise_Region(int region, char amount)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (Region(cell->MapCoords) == region) { // in line; +0x24, +0x38
			cell->Level = static_cast<char>(cell->Level + amount); // +0x11B
		}
	}
}

// gamemd 0x58C1C0 RMG::Is_Unreserved(CellStruct const &) (?)
bool RMG::Is_Unreserved(CellStruct const & cell)
{
	return !Cells[RecordIndex(cell)].unknown_bool_45; // 0xABED10; +0x45
}

// gamemd 0x58C1F0 RMG::Flag_44(CellStruct const &) (?)
bool RMG::Flag_44(CellStruct const & cell)
{
	// AL only; the rest of EAX is the grid pointer's.
	return Cells[RecordIndex(cell)].unknown_bool_44; // +0x44
}

// gamemd 0x58C210 RMG::Reserve(CellStruct const &) (?)
void RMG::Reserve(CellStruct const & cell)
{
	Cells[RecordIndex(cell)].unknown_bool_45 = true; // +0x45
}

// gamemd 0x58C240 RMG::Unreserve(CellStruct const &) (?)
void RMG::Unreserve(CellStruct const & cell)
{
	Cells[RecordIndex(cell)].unknown_bool_45 = false; // +0x45
}

// gamemd 0x58C270 RMG::Clear_Reserved() (?)
void RMG::Clear_Reserved()
{
	int count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	if (count <= 0) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX RMGClearReservedPastEnd: the executable computes the byte's
		// address once, from the count, and clears that one byte (+0x45 of
		// the record past the last) count times; this clears each record's
		// flag.
		for (int i = 0; i < count; ++i) {
			Cells[i].unknown_bool_45 = false;
		}
		return;
	}
	// The record index is the count, fixed before the loop.
	RMGCellDataStruct * const past = Cells + count;
	do {
		--count;
		past->unknown_bool_45 = false; // Cells re-read each time
	} while (count != 0);
}

// gamemd 0x58C6C0 RMG::Reset_Unknown_3C() (?)
void RMG::Reset_Unknown_3C()
{
	int count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; count > 0; ++i, --count) {
		Cells[i].unknown_3C = -1; // +0x3C
	}
}

// gamemd 0x58D0D0 RMG::Set_Unknown_3C(CellStruct const &, int) (?)
void RMG::Set_Unknown_3C(CellStruct const & cell, int value)
{
	Cells[RecordIndex(cell)].unknown_3C = value; // +0x3C
}

// gamemd 0x58D100 RMG::Get_Unknown_3C(CellStruct const &) (?)
int RMG::Get_Unknown_3C(CellStruct const & cell)
{
	return Cells[RecordIndex(cell)].unknown_3C; // +0x3C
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

// gamemd 0x58B7E0 RMG::Get_Tile_Left() (?)
int RMG::Get_Tile_Left()
{
	return TileLeft; // 0xABDFD4
}

// gamemd 0x58B7F0 RMG::Get_Tile_Top() (?)
int RMG::Get_Tile_Top()
{
	return TileTop; // 0xABDFD0
}

// gamemd 0x58B800 RMG::Get_Tile_Width() (?)
int RMG::Get_Tile_Width()
{
	return TileWidth; // 0xABEC90
}

// gamemd 0x58B810 RMG::Get_Tile_Height() (?)
int RMG::Get_Tile_Height()
{
	return TileHeight; // 0xABECD0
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

namespace {

// A cell's centre (slot 18, asked twice: the Y of the first answer, the X
// of the second) as a pixel position (TacticalClass::LeptonsToPixels).
void CellPixels(CellClass const * cell, int * px, int * py)
{
	CoordStruct first;
	int const y = cell->GetCoords(&first)->Y;
	CoordStruct second;
	int const x = cell->GetCoords(&second)->X;
	TacticalClass::Instance->LeptonsToPixels(x, y, px, py); // 0x887324; 0x6D62E0
}

} // namespace

// gamemd 0x58B820 RMG::FindStarts() (?)
void RMG::FindStarts()
{
	StartCount = 0; // 0xABED0C
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	if (scenario == nullptr || TacticalClass::Instance == nullptr) {
		return;
	}
	for (int i = 0; i < 8; ++i) {
		if (!scenario->IsDefinedWaypoint(i)) { // 0x68BD80
			break;
		}
		CellStruct waypoint;
		scenario->GetWaypointCoords(&waypoint, i); // 0x68BCC0
		CellClass const * const cell = MapClass::Instance.GetCellAt(waypoint); // 0x5657A0
		int px = 0;
		int py = 0;
		CellPixels(cell, &px, &py);
		CellStruct again; // the waypoint is asked for again
		scenario->GetWaypointCoords(&again, i);
		StartCells[StartCount] = again; // 0xABE304
		StartTiles[StartCount][0] = px / 60; // 0xABE328
		StartTiles[StartCount][1] = py / 30;
		++StartCount;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	int left = 10000;
	int top = 10000;
	int right = 0;
	int bottom = 0;
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (!map.IsWithinUsableArea(cell->MapCoords, true)) { // 0x578460; +0x24
			continue;
		}
		int px = 0;
		int py = 0;
		CellPixels(cell, &px, &py);
		int const tileX = px / 60;
		int const tileY = py / 30;
		if (tileX < left) {
			left = tileX;
		}
		if (right < tileX) {
			right = tileX;
		}
		if (tileY < top) {
			top = tileY;
		}
		if (bottom < tileY) {
			bottom = tileY;
		}
	}
	TileWidth = right - left;   // 0xABEC90
	TileHeight = bottom - top;  // 0xABECD0
	TileTop = top;              // 0xABDFD0
	TileLeft = left;            // 0xABDFD4
	StartsToScenario(); // in line (the scenario is asked for again)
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

// gamemd 0x5A7FA0 RMG::MarkTile(int, CellStruct const &, bool) (?)
void RMG::MarkTile(int tileIndex, CellStruct const & origin, bool value)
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
			if (!Inside(at.X, at.Y) || file->Cell(type->CellsAcross * y + x) == nullptr) {
				continue;
			}
			Cells[RecordIndex(at)].unknown_bool_46 = value; // 0xABED10; +0x46
		}
	}
}

#include "runtime/vectorclass.h"

// gamemd 0x5A7640 RMG::CellsRect(RectangleStruct *, DynamicVectorClass<CellStruct> const &) (?)
RectangleStruct * RMG::CellsRect(RectangleStruct * result, DynamicVectorClass<CellStruct> const & cells)
{
	short left = 999;
	short top = 999;
	short right = 0;
	short bottom = 0;
	// From the last cell to the first.
	for (int i = cells.Count - 1; i >= 0; --i) {
		CellStruct const cell = cells.Items[i];
		if (cell.X < left) {
			left = cell.X;
		}
		if (cell.Y < top) {
			top = cell.Y;
		}
		if (cell.X > right) {
			right = cell.X;
		}
		if (cell.Y > bottom) {
			bottom = cell.Y;
		}
	}
	result->X = left;
	result->Y = top;
	result->Width = right - left + 1;
	result->Height = bottom - top + 1;
	return result;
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

// gamemd 0x58BE20 RMG::RandomGridCell() (?)
CellStruct RMG::RandomGridCell()
{
	RMGCellDataStruct const * record;
	do {
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
		record = &Cells[MapSeed_DrawIndex(count)]; // 0xABE890 (0x65C780), 0x7ED898; 0xABED10
	} while (record->Coords.X == 0 && record->Coords.Y == 0);
	return record->Coords;
}

// gamemd 0x58BEA0 RMG::RandomBlankGridCell() (?)
CellStruct RMG::RandomBlankGridCell()
{
	int tries = 0;
	for (;;) {
		CellStruct const at = RandomGridCell(); // its loop, in line
		if (++tries > 200) {
			return CellStruct{0, 0};
		}
		if (MapClass::Instance.GetCellAt(at)->Tile_Is_Blank()) { // 0x87F7E8, 0x5657A0; 0x486380
			return at;
		}
	}
}

// gamemd 0x58C5A0 RMG::RandomZoneCell(int, int) (?)
CellStruct RMG::RandomZoneCell(int zone, int region)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Quirk kept: each drawn record is copied over the grid's first record
	// (the grid's address read once, at the start), and the copy is what is
	// looked at.
	RMGCellDataStruct * const first = Cells; // 0xABED10
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	int draws = 0;
	for (;;) {
		int const index = MapSeed_DrawIndex(count);
		*first = Cells[index]; // rep movs, 0x14 words
		if (++draws >= 100) {
			return CellStruct{0, 0};
		}
		CellClass * const cell = map.GetCellAt(first->Coords); // 0x5657A0, before the test of the cell
		if (first->Coords.X == 0 && first->Coords.Y == 0) {
			continue;
		}
		if (map.GetMovementZoneType(cell->MapCoords, MovementZone::Normal, false) != zone) { // 0x56D230; +0x24
			continue;
		}
		if (!cell->Tile_Is_Blank()) { // 0x486380
			continue;
		}
		if (region == -1 || first->MapRegionIndex == region) { // +0x38
			return first->Coords;
		}
	}
}
