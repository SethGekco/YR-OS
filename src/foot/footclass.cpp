#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"

CellStruct Jumpjet_NoCell = {0, 0};

// gamemd 0x4DF0D0 FootClass::AbortMotion()
void FootClass::AbortMotion()
{
	unknown_5A0 = nullptr;
	Destination = nullptr;
}

// gamemd 0x4DA1C0 FootClass::ClearNavigationList()
void FootClass::ClearNavigationList()
{
	NavQueue.Clear(); // through the vector's vtable (slot 3)
}

// FootClass::SetSpeedPercentage(double) at 0x4D3710: no pseudocode
// (vtable-only); from the disassembly: two x87 compares, against 1.0
// (0x7E1718) and 0.0 (0x7E2800).
void FootClass::SetSpeedPercentage(double percentage)
{
	// Not below 1.0 (an ordered compare): the full speed.
	if (percentage >= 1.0) {
		SpeedPercentage = 1.0;
		return;
	}
	// Neither below nor equal to zero, and not a NaN: the value itself.
	if (percentage > 0.0) {
		SpeedPercentage = percentage;
		return;
	}
	// Zero, negative or a NaN (the first compare is unordered for a NaN and
	// falls through to here).
	SpeedPercentage = 0.0;
}

// gamemd 0x4135A0 FootClass::Jumpjet_LocationClear()
bool FootClass::Jumpjet_LocationClear() const
{
	FootClass const * const occupant = GetCell()->Jumpjet; // slot 111
	return occupant != nullptr && occupant != this;
}

// gamemd 0x4E00B0 FootClass::Jumpjet_OccupyCell(CellStruct)
void FootClass::Jumpjet_OccupyCell(CellStruct cell)
{
	CellStruct const none = Jumpjet_NoCell;
	if (CurrentJumpjetMapCoords.X == none.X && CurrentJumpjetMapCoords.Y == none.Y) {
		CurrentJumpjetMapCoords = cell;
		return;
	}
	if (cell.X != none.X || cell.Y != none.Y) {
		// The old cell forgets this jumpjet (the cell is looked up twice in
		// the original, once per access).
		if (MapClass::Instance.GetCellAt(CurrentJumpjetMapCoords)->Jumpjet == this) {
			MapClass::Instance.GetCellAt(CurrentJumpjetMapCoords)->Jumpjet = nullptr;
		}
	}
	CurrentJumpjetMapCoords = cell;
}

// gamemd 0x4DE710 FootClass::RemoveFirstPassenger()
FootClass * FootClass::RemoveFirstPassenger()
{
	FootClass * const passenger = Passengers.RemoveFirstPassenger();
	if (GetTechnoType()->Gunner && Passengers.NumPassengers == 0) {
		RemoveGunner(passenger); // through the vtable (slot 310)
	}
	return passenger;
}
