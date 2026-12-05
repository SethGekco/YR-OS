// The map's cell helpers of wave 26 (w26a10, middle range): a random cell
// in the bounds, cells snapped to a grid and the visible area's ninths,
// the largest water zone and the walls' owners. See map/mapclass.h.
#include "map/mapclass.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"

// gamemd 0x577A50 MapClass::RandomCellInBounds(CellStruct *) const (?)
CellStruct * MapClass::RandomCellInBounds(CellStruct * result) const
{
	// The global map's bounds (0x87F90C on), whatever `this` is.
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230, +0x218
	LTRBStruct const & bounds = Instance.MapCoordBounds;   // +0x124
	short const x = static_cast<short>(bounds.Left + random.RandomRanged(0, bounds.Right - 1)); // 0x65C7E0
	short const y = static_cast<short>(bounds.Top + random.RandomRanged(0, bounds.Bottom - 1));
	*result = CellStruct{x, y};
	return result;
}

// gamemd 0x578880 MapClass::GridCellAt(CellStruct const *, int, bool) const (?)
CellClass * MapClass::GridCellAt(CellStruct const * cell, int step, bool exact) const
{
	// The cells are the global map's (0x87F924, GetCellAt in line), the
	// rectangles this map's.
	MapClass const & cells = Instance;
	if (step == 1) {
		return cells.GetCellAt(*cell);
	}
	int x = cell->X;
	int y = cell->Y;
	// The visible area's corner as the cell walks have it (both kept as
	// shorts).
	int const cornerX = static_cast<short>(VisibleRect.Y + VisibleRect.X + 1);                // +0x100, +0xFC
	int const cornerY = static_cast<short>(MapRect.Width - VisibleRect.X + VisibleRect.Y);    // +0xF4
	int const offX = (cornerX - x + step * 6000) % step;
	int const offY = (cornerY - y + step * 6000) % step;
	if (offX > 0) {
		x += step - offX;
	}
	if (offY > 0) {
		y += step - offY;
	}
	int const diagonal = cornerY + cornerX;
	if (!exact) {
		int const sum = x + y;
		int const height = VisibleRect.Height; // +0x108
		if (sum >= height * 2 / 3 + diagonal) {
			// Past two thirds: back half a step while short of four thirds
			// (and the step above 2), else back a step less one. The
			// arithmetic is in words.
			short const back = static_cast<short>(sum < height * 4 / 3 + diagonal && step > 2 ? step / 2 : step - 1);
			x = static_cast<short>(x - back);
			y = static_cast<short>(y - back);
		}
	}
	return cells.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

// gamemd 0x578B70 MapClass::ScreenNinthOf(CellStruct const *) const (?)
int MapClass::ScreenNinthOf(CellStruct const * cell) const
{
	int const cornerX = static_cast<short>(VisibleRect.Y + VisibleRect.X + 1);
	int const cornerY = static_cast<short>(MapRect.Width - VisibleRect.X + VisibleRect.Y);
	int const across = VisibleRect.Width * 2 - 1; // +0x104
	int const down = VisibleRect.Height * 2 - 1;  // +0x108
	int column = (cornerY - (across % 3 != 0 ? 1 : 0) - cornerX - cell->Y + cell->X) / (across / 3);
	int row = (cell->Y - (down % 3 != 0 ? 1 : 0) - cornerY - cornerX + cell->X) / (down / 3);
	if (column == 3) {
		column = 2;
	}
	if (row == 3) {
		row = 2;
	}
	return row * 3 + column + 1;
}

// gamemd 0x578C50 MapClass::ScreenNinthCell(CellStruct *, int) const (?)
CellStruct * MapClass::ScreenNinthCell(CellStruct * result, int ninth) const
{
	int const across = VisibleRect.Width * 2 - 1;
	int const down = VisibleRect.Height * 2 - 1;
	int const column = (ninth - 1) % 3 * (across / 3) + (across % 3 != 0 ? 1 : 0);
	int const row = down / 3 * ((ninth - 1) / 3) + (down % 3 != 0 ? 1 : 0);
	short const cornerX = static_cast<short>(VisibleRect.Y + VisibleRect.X + 1);
	short const cornerY = static_cast<short>(MapRect.Width - VisibleRect.X + VisibleRect.Y);
	// The halves rounded toward zero, the sums in words.
	result->X = static_cast<short>(static_cast<short>(((column & 1) + row + (row & 1) + column) / 2) + cornerX);
	result->Y = static_cast<short>(static_cast<short>((row - column) / 2) + cornerY);
	return result;
}

// gamemd 0x583AD0 MapClass::LargestWaterZone(int *) const (?)
int MapClass::LargestWaterZone(int * zone) const
{
	// The count of each zone (a DynamicVectorClass<int> on the frame,
	// 0x477BE0, growing by 10).
	DynamicVectorClass<int> counts(0, nullptr);
	MapClass & map = Instance; // 0x87F7E8: the walk is the global map's
	map.ZoneIteratorReset();   // in line (0x87F904, 0x87F908)
	for (CellClass * cell = map.ZoneIteratorNext(); cell != nullptr; cell = map.ZoneIteratorNext()) { // 0x578710
		if (cell->Passability != static_cast<int>(PassabilityType::Water)) { // +0x4C
			continue;
		}
		int const found = GetMovementZoneType(cell->MapCoords, MovementZone::Water, false); // 0x56D230; +0x24
		if (found < 0) {
			continue;
		}
		// The list grown with zeros (AddItem in line, as many rounds as it
		// lacks entries: a round that cannot add adds nothing).
		for (int rounds = found - counts.Count + 1; rounds > 0; --rounds) {
			counts.AddItem(0);
		}
		++counts.Items[found]; // quirk kept: not checked against a list that could not grow
	}
	int best = -1;
	int most = 0;
	for (int i = 0; i < counts.Count; ++i) {
		if (counts.Items[i] > most) {
			best = i;
			most = counts.Items[i];
		}
	}
	*zone = best;
	return best >= 0 ? counts.Items[best] : 0;
}

// gamemd 0x5855A0 MapClass::AssignWallOwners() (?)
void MapClass::AssignWallOwners()
{
	CellIteratorReset(); // in line
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		if (cell->OverlayTypeIndex == -1 || !OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Wall) { // +0x44; 0xA83D84; +0x2A8
			continue;
		}
		int best = -1;
		int nearest = 0x7FFFFFFF;
		for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50, read again each step
			BuildingClass * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
			int const distance = building->DistanceFrom3D(cell); // 0x5F6360, asked first
			if (building->IsAlive && building->IsOnMap && building->Owner->Type->WallOwner // +0x90, +0x74; +0x21C, +0x34, +0x1A7
				&& (best == -1 || distance < nearest)) {
				nearest = distance;
				best = i;
			}
		}
		if (best != -1) {
			cell->WallOwnerIndex = BuildingClass::Array.Items[best]->Owner->ArrayIndex; // +0x50; +0x30
		}
	}
}
