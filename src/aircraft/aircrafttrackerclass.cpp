#include "aircraft/aircrafttrackerclass.h"

#include "map/mapclass.h"
#include "techno/technoclass.h"

AircraftTrackerClass AircraftTrackerClass::Instance;
CellStruct const AircraftTrackerClass::NoCell{0, 0};

// gamemd 0x412AC0 AircraftTrackerClass::GetVectorIndex(CellStruct)
int AircraftTrackerClass::GetVectorIndex(CellStruct cell) const
{
	int const x = cell.X < 0 ? 0 : cell.X;
	int const y = cell.Y < 0 ? 0 : cell.Y;
	// The two words at 0x87F914 and 0x87F918 (the global map's, not a
	// member of the tracker). The executable divides by a twentieth of each
	// unchecked, a divide fault on a map under 20 cells wide or high; here
	// such a map has one column or row.
	int const columnWidth = MapClass::Instance.MapCoordBounds.Right / 20;
	int const rowHeight = MapClass::Instance.MapCoordBounds.Bottom / 20;
	int column = columnWidth != 0 ? x / columnWidth : 0;
	if (column > 19) {
		column = 19;
	}
	int row = rowHeight != 0 ? y / rowHeight : 0;
	if (row > 19) {
		row = 19;
	}
	return column + row * 20;
}

// gamemd 0x4134A0 AircraftTrackerClass::Add(TechnoClass *)
void AircraftTrackerClass::Add(TechnoClass * entry)
{
	CellStruct cell;
	entry->GetMapCoords(&cell);
	entry->SetLastFlightMapCoords(cell);
	// GetVectorIndex and DynamicVectorClass::AddItem are inlined here; a
	// list that cannot grow drops the entry silently.
	int const index = GetVectorIndex(cell);
	TrackerVectors[index / 20][index % 20].AddItem(entry);
}

// gamemd 0x4135D0 AircraftTrackerClass::Remove(TechnoClass *)
void AircraftTrackerClass::Remove(TechnoClass * entry)
{
	CellStruct cell;
	entry->GetLastFlightMapCoords(&cell);
	entry->SetLastFlightMapCoords(NoCell);
	// The list is the one of the cell remembered, not of where the object
	// is now. GetVectorIndex and the removal are inlined.
	int const index = GetVectorIndex(cell);
	DynamicVectorClass<TechnoClass *> & list = TrackerVectors[index / 20][index % 20];
	int const position = list.FindItemIndex(entry);
	if (position != -1) {
		list.RemoveItem(position);
	}
}

// gamemd 0x4137A0 AircraftTrackerClass::Get()
TechnoClass * AircraftTrackerClass::Get()
{
	if (CurrentVector.Count == 0) {
		return nullptr;
	}
	// The first item is looked up again before it is removed, so of a
	// vector holding an object twice only the first entry goes.
	TechnoClass * const first = CurrentVector.Items[0];
	int const position = CurrentVector.FindItemIndex(first);
	if (position != -1) {
		CurrentVector.RemoveItem(position);
	}
	return first;
}

// gamemd 0x413800 AircraftTrackerClass::Clear()
void AircraftTrackerClass::Clear()
{
	// YRpp declares a bool result; the function sets none (eax is left as
	// the last SetCapacity's answer).
	for (auto & row : TrackerVectors) {
		for (DynamicVectorClass<TechnoClass *> & list : row) {
			int const capacity = list.Capacity;
			list.Clear();
			list.SetCapacity(capacity, nullptr);
		}
	}
	int const capacity = CurrentVector.Capacity;
	CurrentVector.Clear();
	CurrentVector.SetCapacity(capacity, nullptr);
}

// gamemd 0x4138C0 AircraftTrackerClass::Update(TechnoClass *, CellStruct, CellStruct)
void AircraftTrackerClass::Update(TechnoClass * entry, CellStruct oldCell, CellStruct newCell)
{
	entry->SetLastFlightMapCoords(newCell);
	// GetVectorIndex inlined twice, then the removal and AddItem.
	int const oldIndex = GetVectorIndex(oldCell);
	int const newIndex = GetVectorIndex(newCell);
	if (oldIndex == newIndex) {
		return;
	}
	DynamicVectorClass<TechnoClass *> & oldList = TrackerVectors[oldIndex / 20][oldIndex % 20];
	int const position = oldList.FindItemIndex(entry);
	if (position != -1) {
		oldList.RemoveItem(position);
	}
	TrackerVectors[newIndex / 20][newIndex % 20].AddItem(entry);
}
