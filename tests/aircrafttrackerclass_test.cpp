// VERIFIES 0x412AC0 (AircraftTrackerClass::GetVectorIndex), VERIFIES 0x4134A0 (Add),
// VERIFIES 0x4135D0 (Remove), VERIFIES 0x4137A0 (Get), VERIFIES 0x413800 (Clear), VERIFIES 0x4138C0 (Update).
// Expected list numbers worked out by hand: on a map whose bounds are
// 100 by 200 a list covers 5 columns and 10 rows of cells, so the cell
// (23, 57) is column 4, row 5: list 4 + 5 * 20 = 104.
#include "fakes.h"

#include "aircraft/aircrafttrackerclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The centre of a cell, in leptons.
CoordStruct At(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

int Total(AircraftTrackerClass const & tracker)
{
	int total = 0;
	for (auto const & row : tracker.TrackerVectors) {
		for (auto const & list : row) {
			total += list.Count;
		}
	}
	return total;
}

} // namespace

int main()
{
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds.Right = 100;
	MapClass::Instance.MapCoordBounds.Bottom = 200;

	static AircraftTrackerClass tracker;

	// GetVectorIndex
	Check("index of (23, 57)", tracker.GetVectorIndex(CellStruct{23, 57}) == 104);
	Check("index of (0, 0)", tracker.GetVectorIndex(CellStruct{0, 0}) == 0);
	Check("index of (4, 9): still the first list", tracker.GetVectorIndex(CellStruct{4, 9}) == 0);
	Check("index of (5, 10): the next column and row", tracker.GetVectorIndex(CellStruct{5, 10}) == 21);
	Check("negative coordinates count as 0", tracker.GetVectorIndex(CellStruct{-7, -300}) == 0);
	Check("a negative X alone", tracker.GetVectorIndex(CellStruct{-1, 57}) == 100);
	Check("both clamp to 19", tracker.GetVectorIndex(CellStruct{500, 500}) == 399);
	Check("the column clamps alone", tracker.GetVectorIndex(CellStruct{100, 0}) == 19);
	Check("the last cell inside", tracker.GetVectorIndex(CellStruct{99, 199}) == 399);
	if constexpr (Fixes::Enabled) {
		// The executable divides by zero here (FIX AircraftTrackerSmallMap).
		MapClass::Instance.MapCoordBounds.Right = 19;
		MapClass::Instance.MapCoordBounds.Bottom = 7;
		Check("fix: a map under 20 cells has one list", tracker.GetVectorIndex(CellStruct{12, 5}) == 0);
		MapClass::Instance.MapCoordBounds.Right = 100;
		MapClass::Instance.MapCoordBounds.Bottom = 200;
	}

	// Add: the list of the cell the object is over; the object remembers it.
	FakeFoot plane(AbstractType::Aircraft);
	plane.Location = At(23, 57);
	FakeFoot other(AbstractType::Aircraft);
	other.Location = At(24, 58);
	tracker.Add(&plane);
	Check("Add: entered in list 104", tracker.TrackerVectors[5][4].Count == 1 && tracker.TrackerVectors[5][4].Items[0] == &plane);
	Check("Add: the cell is remembered", plane.LastFlightMapCoords.X == 23 && plane.LastFlightMapCoords.Y == 57);
	tracker.Add(&other);
	Check("Add: a second object in the same list", tracker.TrackerVectors[5][4].Count == 2 && tracker.TrackerVectors[5][4].Items[1] == &other);
	Check("Add: nothing anywhere else", Total(tracker) == 2);

	// Update: the same list keeps the entry, another one takes it over.
	tracker.Update(&plane, CellStruct{23, 57}, CellStruct{24, 59});
	Check("Update inside a list: remembered", plane.LastFlightMapCoords.X == 24 && plane.LastFlightMapCoords.Y == 59);
	Check("Update inside a list: not moved", tracker.TrackerVectors[5][4].Count == 2 && tracker.TrackerVectors[5][4].Items[0] == &plane);
	tracker.Update(&plane, CellStruct{24, 59}, CellStruct{25, 60});
	Check("Update across lists: left the old one", tracker.TrackerVectors[5][4].Count == 1 && tracker.TrackerVectors[5][4].Items[0] == &other);
	Check("Update across lists: entered the new one", tracker.TrackerVectors[6][5].Count == 1 && tracker.TrackerVectors[6][5].Items[0] == &plane);
	Check("Update across lists: remembered", plane.LastFlightMapCoords.X == 25 && plane.LastFlightMapCoords.Y == 60);
	// An object the old list does not hold is entered all the same.
	FakeFoot stray(AbstractType::Aircraft);
	tracker.Update(&stray, CellStruct{0, 0}, CellStruct{99, 199});
	Check("Update of an unlisted object enters it", tracker.TrackerVectors[19][19].Count == 1 && Total(tracker) == 3);

	// Remove: from the list of the cell remembered, not of where it is.
	plane.Location = At(0, 0);
	tracker.Remove(&plane);
	Check("Remove: out of the remembered list", tracker.TrackerVectors[6][5].Count == 0 && Total(tracker) == 2);
	Check("Remove: remembers the tracker's no-cell", plane.LastFlightMapCoords.X == 0 && plane.LastFlightMapCoords.Y == 0);
	tracker.Remove(&plane);
	Check("Remove: an object in no list changes nothing", Total(tracker) == 2);

	// Get: the first object of CurrentVector, which loses it.
	Check("Get: null while empty", tracker.Get() == nullptr);
	tracker.CurrentVector.AddItem(&plane);
	tracker.CurrentVector.AddItem(&other);
	tracker.CurrentVector.AddItem(&plane);
	Check("Get: the first", tracker.Get() == &plane && tracker.CurrentVector.Count == 2);
	Check("Get: the second", tracker.Get() == &other && tracker.CurrentVector.Count == 1);
	Check("Get: the third", tracker.Get() == &plane && tracker.CurrentVector.Count == 0);
	Check("Get: null again", tracker.Get() == nullptr);

	// Clear: every list and CurrentVector emptied, the room kept.
	tracker.CurrentVector.AddItem(&other);
	int const room = tracker.TrackerVectors[5][4].Capacity;
	tracker.Clear();
	Check("Clear: the lists are empty", Total(tracker) == 0);
	Check("Clear: CurrentVector is empty", tracker.CurrentVector.Count == 0);
	Check("Clear: a list keeps its capacity", room > 0 && tracker.TrackerVectors[5][4].Capacity == room);
	tracker.Add(&other);
	Check("Clear: the lists take objects again", tracker.TrackerVectors[5][4].Count == 1);
	tracker.Clear();

	Check("the one tracker starts empty", Total(AircraftTrackerClass::Instance) == 0);
	Check("the no-cell is (0, 0)", AircraftTrackerClass::NoCell.X == 0 && AircraftTrackerClass::NoCell.Y == 0);

	MapClass::Instance.MapCoordBounds = savedBounds;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
