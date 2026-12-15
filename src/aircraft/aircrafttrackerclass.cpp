#include "aircraft/aircrafttrackerclass.h"

#include "cell/cellclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"

// The 401 vectors empty (VectorClass(0, null) 0x40BD00 on each, Count 0, a
// growth of 10); the destructor registered with atexit.
// gamemd 0x412870 AircraftTrackerClass::Instance initializer (?)
AircraftTrackerClass AircraftTrackerClass::Instance;

// gamemd 0x4128F0 AircraftTrackerClass::~AircraftTrackerClass() (?)
AircraftTrackerClass::~AircraftTrackerClass()
{
	// Each list (row by row) and then CurrentVector: Clear (slot 3) and
	// SetCapacity (slot 2) back to the capacity it had, a fresh empty
	// block. The members' destructors then free those blocks
	// (CurrentVector first, then the 400 from the last).
	for (auto & row : TrackerVectors) {
		for (DynamicVectorClass<TechnoClass *> & vector : row) {
			int const capacity = vector.Capacity; // +0x08
			vector.Clear();
			vector.SetCapacity(capacity, nullptr);
		}
	}
	int const capacity = CurrentVector.Capacity; // +0x2588
	CurrentVector.Clear();
	CurrentVector.SetCapacity(capacity, nullptr);
}
CellStruct const AircraftTrackerClass::NoCell{0, 0};

// gamemd 0x412AC0 AircraftTrackerClass::GetVectorIndex(CellStruct)
int AircraftTrackerClass::GetVectorIndex(CellStruct cell) const
{
	int const x = cell.X < 0 ? 0 : cell.X;
	int const y = cell.Y < 0 ? 0 : cell.Y;
	// The two words at 0x87F914 and 0x87F918 (the global map's, not a
	// member of the tracker), a twentieth of each divided by unchecked.
	int const columnWidth = MapClass::Instance.MapCoordBounds.Right / 20;
	int const rowHeight = MapClass::Instance.MapCoordBounds.Bottom / 20;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftTrackerSmallMap: the executable divides by zero on a
		// map under 20 cells wide or high (a fault); this gives such a map
		// one column or row.
		if (columnWidth == 0 || rowHeight == 0) {
			int column = columnWidth != 0 ? x / columnWidth : 0;
			int row = rowHeight != 0 ? y / rowHeight : 0;
			return (column > 19 ? 19 : column) + (row > 19 ? 19 : row) * 20;
		}
	}
	int column = x / columnWidth;
	if (column > 19) {
		column = 19;
	}
	int row = y / rowHeight;
	if (row > 19) {
		row = 19;
	}
	return column + row * 20;
}

// gamemd 0x4129C0 AircraftTrackerClass::AppendList(int) (?)
void AircraftTrackerClass::AppendList(int index)
{
	DynamicVectorClass<TechnoClass *> const & list = TrackerVectors[index / 20][index % 20];
	// The count is read once; each item is fetched through the list's
	// vtable (slot 6, the indexed read) and DynamicVectorClass::AddItem is
	// inlined.
	int const count = list.Count;
	for (int i = 0; i < count; ++i) {
		CurrentVector.AddItem(list.Items[i]);
	}
}

// gamemd 0x412A40 AircraftTrackerClass::NeighborIndex(int, int, int) (?)
int AircraftTrackerClass::NeighborIndex(int index, int columns, int rows)
{
	int column = index % 20 + columns;
	if (column < 0) {
		column = 0;
	} else if (column > 19) {
		column = 19;
	}
	int row = index / 20 + rows;
	if (row < 0) {
		row = 0;
	} else if (row > 19) {
		row = 19;
	}
	return column + row * 20;
}

// gamemd 0x412B40 AircraftTrackerClass::FillCurrentVector(CellClass *, int)
void AircraftTrackerClass::FillCurrentVector(CellClass * cell, int range)
{
	if (range < 2) {
		range = 1;
	}
	CoordStruct coords;
	cell->GetCoords(&coords); // slot 18
	CellStruct const centre = Coord2Cell(coords);
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): every list of the square.
		if (Library::Delta4::Tracker_Square(this, centre, range)) {
			return;
		}
	}
	// GetVectorIndex is inlined five times and the clamped neighbor step
	// (NeighborIndex) in the arms and the first diagonal.
	int const home = GetVectorIndex(centre);
	AppendList(home);

	// One straight arm: from the list of `from` back to the home list, one
	// list per step; the answer is the number of lists added. The far end
	// is computed in 16-bit words. A range that carries a coordinate past
	// 32767 lands on list column or row 0 on the wrong side of home, and
	// the walk then never arrives (in the executable as here).
	auto const arm = [this, home](int x, int y, int columns, int rows) {
		int steps = 0;
		int index = GetVectorIndex(CellStruct(static_cast<short>(x), static_cast<short>(y)));
		while (index != home) {
			++steps;
			AppendList(index);
			index = NeighborIndex(index, columns, rows);
		}
		return steps;
	};
	int const east = arm(centre.X + range, centre.Y, -1, 0);
	int const north = arm(centre.X, centre.Y - range, 0, 1);
	int const south = arm(centre.X, centre.Y + range, 0, -1);
	int const west = arm(centre.X - range, centre.Y, 1, 0);

	// One diagonal: as many steps as the shorter arm has lists, then the
	// two lists a knight's move from home when both arms have more than
	// one.
	auto const diagonal = [this, home](int first, int second, int columns, int rows) {
		if (first == 0 || second == 0) {
			return;
		}
		int index = home;
		for (int left = first < second ? first : second; left > 0; --left) {
			index = NeighborIndex(index, columns, rows);
			AppendList(index);
		}
		if (first > 1 && second > 1) {
			AppendList(NeighborIndex(home, columns * 2, rows));
			AppendList(NeighborIndex(home, columns, rows * 2));
		}
	};
	diagonal(north, west, -1, -1);
	diagonal(south, west, -1, 1);
	diagonal(north, east, 1, -1);
	diagonal(south, east, 1, 1);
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

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x4136C0 AircraftTrackerClass::Load(IStream *) (?)
long AircraftTrackerClass::Load(IStream * stream)
{
	for (int index = 0; index < 400; ++index) {
		DynamicVectorClass<TechnoClass *> & list = TrackerVectors[index / 20][index % 20]; // 0x18 bytes each
		// The executable reads the count over its argument's word; a
		// stream that delivers fewer than 4 bytes leaves 0 here.
		int count = 0;
		long result = stream->Read(&count, 4, nullptr); // slot +0x0C
		if (static_cast<int>(result) < 0) {
			return result;
		}
		for (int i = 0; i < count; ++i) {
			unsigned char bytes[4] = {};
			result = stream->Read(bytes, 4, nullptr);
			if (static_cast<int>(result) < 0) {
				return result;
			}
			// AddItem inlined: an id the list cannot take is lost.
			list.AddItem(TriggerImage::FromId<TechnoClass>(TriggerImage::Get32(bytes, 0)));
		}
		// The first `count` items to the swizzle manager (0x6CF240 on
		// 0xB0C110), unchecked: past the items the list holds when it
		// could not take them all.
		int walked = count;
		if constexpr (Fixes::Enabled) {
			// FIX AircraftTrackerLoadSwizzleBound: the executable hands the
			// swizzle manager the first `count` slots whether the list
			// took that many or not (slots past its storage, written
			// through later); this hands only those the list holds.
			if (walked > list.Count) {
				walked = list.Count;
			}
		}
		for (int i = 0; i < walked; ++i) {
			SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
		}
	}
	return 0;
}

// gamemd 0x413850 AircraftTrackerClass::Save(IStream *) (?)
long AircraftTrackerClass::Save(IStream * stream)
{
	for (int index = 0; index < 400; ++index) {
		DynamicVectorClass<TechnoClass *> const & list = TrackerVectors[index / 20][index % 20];
		int const count = list.Count; // +0x10
		long result = stream->Write(&count, 4, nullptr); // slot +0x10
		if (static_cast<int>(result) < 0) {
			return result;
		}
		for (int i = 0; i < count; ++i) {
			unsigned char bytes[4];
			TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(list.Items[i])); // the pointer's 32-bit id
			result = stream->Write(bytes, 4, nullptr);
			if (static_cast<int>(result) < 0) {
				return result;
			}
		}
	}
	return 0;
}
