// The multiplayer start cells handed to the houses (session/netsharestarts.h),
// wave 21a.

#include "session/netsharestarts.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

namespace {

// The sum of the distances from cell `i` to every taken cell: the
// differences as shorts, squared and summed as doubles, the game's square
// root (0x4CAC40) truncated by _ftol (0x7C5F00) and kept as a short.
int Distance_To_Taken(DynamicVectorClass<CellStruct> const * cells, unsigned char const * taken, int i)
{
	int sum = 0;
	for (int k = 0; k < cells->Count; ++k) { // the count read again each time round
		if (taken[k] == 0) {
			continue;
		}
		double const dx = static_cast<short>(cells->Items[i].X - cells->Items[k].X);
		double const dy = static_cast<short>(cells->Items[i].Y - cells->Items[k].Y);
		sum += static_cast<short>(FPU::Ftol(Math::sqrt(dx * dx + dy * dy)));
	}
	return sum;
}

// The cell chosen: marked taken, its house recorded, copied out.
CellStruct * Take(CellStruct * result, int houseIndex, DynamicVectorClass<CellStruct> * cells,
	unsigned char * taken, int pick)
{
	taken[pick] = 1;
	ScenarioClass::Instance->HouseIndices[pick] = houseIndex; // +0x1180
	*result = cells->Items[pick];
	return result;
}

} // namespace

// gamemd 0x5EE6F0 NetShare::Pick_Starting_Cell(CellStruct*, int, DynamicVectorClass<CellStruct>*, unsigned char*, bool) (?)
CellStruct * NetShare::Pick_Starting_Cell(CellStruct * result, int houseIndex, DynamicVectorClass<CellStruct> * cells,
	unsigned char * taken, bool first)
{
	int count = cells->Count; // +0x10
	int takenCount = 0;
	for (int i = 0; i < count; ++i) {
		if (taken[i] != 0) {
			++takenCount;
		}
	}

	if (takenCount == 0 && first) {
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, count - 1); // +0x218; 0x65C7E0
		return Take(result, houseIndex, cells, taken, pick);
	}

	if (takenCount == 2 && !first) {
		// The (r + 1)th free cell. The count is read again after the draw.
		int const r = ScenarioClass::Instance->Random.RandomRanged(0, count - 3);
		count = cells->Count;
		int seen = 0;
		for (int i = 0; i < count; ++i) {
			if (taken[i] != 0) {
				continue;
			}
			++seen;
			if (seen == r + 1) {
				return Take(result, houseIndex, cells, taken, i);
			}
		}
		// None found: the farthest cell below (takenCount is still 2).
	}

	int pick = -1;
	if (takenCount == 1) {
		// The nearest free cell: a smaller sum, or the first one seen.
		int best = -1;
		for (int i = 0; i < cells->Count; ++i) {
			if (taken[i] != 0) {
				continue;
			}
			int const sum = Distance_To_Taken(cells, taken, i);
			if (sum < best || best < 0) {
				best = sum;
				pick = i;
			}
		}
	} else {
		// The farthest free cell: a larger sum than any before (the
		// first free cell always beats the -1 start).
		int best = -1;
		for (int i = 0; i < cells->Count; ++i) {
			if (taken[i] != 0) {
				continue;
			}
			int const sum = Distance_To_Taken(cells, taken, i);
			if (sum > best) {
				best = sum;
				pick = i;
			}
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX StartCellNoneFree: with no free cell the executable writes
		// taken[-1] and HouseIndices[-1] and copies the cell before the
		// vector's items (heap data, garbage C++ cannot reproduce); this
		// writes nothing and leaves `result` as it was.
		if (pick < 0) {
			return result;
		}
	}
	return Take(result, houseIndex, cells, taken, pick);
}

// gamemd 0x5EE9D0 NetShare::Assign_Starting_Points(bool) (?)
void NetShare::Assign_Starting_Points(bool official)
{
	(void)official; // moved to DL for 0x688380, which does not read it
	DynamicVectorClass<CellStruct> cells;
	ScenarioClass::StartingCells(&cells); // 0x688380

	unsigned char taken[16];
	for (int i = 0; i < 16; ++i) {
		taken[i] = ScenarioClass::Instance->HouseIndices[i] != -1 ? 1 : 0; // +0x1180
	}

	// The humans first. The debug prints ("Assigning Starting Points for
	// house %d (%s)", "Starting point for house %d is x=%d y=%d", the
	// latter given the base centre's X and Y read with GetBaseCenter) are
	// compiled out (0x4068E0, library.tsv), and the reads go with them.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238, read again each time round
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house->Type->MultiplayPassive || !house->IsHumanPlayer) { // +0x34 -> +0x1A6; +0x1EC
			continue;
		}
		// The last start position recorded for this house, if any.
		int given = -1;
		for (int k = 0; k < 16; ++k) {
			if (ScenarioClass::Instance->HouseIndices[k] == i) {
				given = k;
			}
		}
		if (given >= 0) {
			// Unchecked, as in the executable: a position past the cells
			// reads beyond the list.
			if constexpr (Fixes::Enabled) {
				// FIX NetStartPointCellBound: the executable reads the
				// starting cell of a recorded position past the cells
				// (beyond the list); this leaves that house's spawn cell
				// alone.
				if (given >= cells.Count) {
					continue;
				}
			}
			house->SetBaseSpawnCell(cells.Items[given]); // 0x50E000
			continue;
		}
		// The executable's stack cell, never read there: Pick_Starting_Cell
		// always writes it (with no free cell, the word before the list's
		// items). Unset (0, 0) only under FIX StartCellNoneFree.
		CellStruct cell{};
		house->SetBaseSpawnCell(*Pick_Starting_Cell(&cell, i, &cells, taken, true));
	}

	// Then the computer players.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->Type->MultiplayPassive || house->IsHumanPlayer) {
			continue;
		}
		CellStruct cell{}; // as above
		house->SetBaseSpawnCell(*Pick_Starting_Cell(&cell, i, &cells, taken, false));
	}
	// The list's storage is freed by its destructor (vtable 0x7E38D0).
}
