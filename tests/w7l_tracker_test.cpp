// VERIFIES 0x412B40 (AircraftTrackerClass::FillCurrentVector)
// VERIFIES 0x4129C0 (AircraftTrackerClass::AppendList)
// VERIFIES 0x412A40 (AircraftTrackerClass::NeighborIndex)
// VERIFIES 0x413A30 (Coord2Cell)
// VERIFIES 0x413A70 (DynamicVectorClass<TechnoClass *>::AddItem)
//
// Expected values worked out by hand. The map bounds are 400 by 400, so a
// list covers 20 by 20 cells and the cell (210, 210) is column 10, row 10:
// list 210. Every list holds one marker (a pointer nothing dereferences,
// numbered after its list), so the order of CurrentVector is the order the
// lists were visited in:
//   range 25: each arm starts one list away. Home 210; east 211; north 190;
//   south 230; west 209; then one diagonal step each: north-west 189,
//   south-west 229, north-east 191, south-east 231.
//   range 45: each arm starts two lists away and walks home: east 212, 211;
//   north 170, 190; south 250, 230; west 208, 209. Diagonals two steps and
//   the two knight's-move lists: north-west 189, 168, then 188 (two columns
//   left, one row up) and 169 (one left, two up); south-west 229, 248, 228,
//   249; north-east 191, 172, 192, 171; south-east 231, 252, 232, 251.
#include "fakes.h"

#include "aircraft/aircrafttrackerclass.h"
#include "cell/cellclass.h"
#include "library/library.h"
#include "map/mapclass.h"

#include <cstdint>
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

TechnoClass * Marker(int list, int which = 0)
{
	return reinterpret_cast<TechnoClass *>(static_cast<std::uintptr_t>(0x100000 + list * 16 + which * 4));
}

bool Holds(AircraftTrackerClass const & tracker, int const * lists, int count)
{
	if (tracker.CurrentVector.Count != count) {
		std::printf("  count %d, expected %d\n", tracker.CurrentVector.Count, count);
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (tracker.CurrentVector.Items[i] != Marker(lists[i])) {
			std::printf("  item %d is not list %d's\n", i, lists[i]);
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds.Right = 400;
	MapClass::Instance.MapCoordBounds.Bottom = 400;

	// Coord2Cell: a division by 256 rounding toward zero.
	{
		CellStruct const cell = Coord2Cell(CoordStruct{210 * 256 + 128, 3 * 256 + 255, 999});
		Check("Coord2Cell: whole cells", cell.X == 210 && cell.Y == 3);
		CellStruct const negative = Coord2Cell(CoordStruct{-1, -257, 0});
		Check("Coord2Cell: toward zero for negatives", negative.X == 0 && negative.Y == -1);
		CellStruct const low = Coord2Cell(CoordStruct{-256, 255, 0});
		Check("Coord2Cell: exact negative cell", low.X == -1 && low.Y == 0);
		CellStruct const wide = Coord2Cell(CoordStruct{0x1000000 + 5 * 256, 0, 0});
		Check("Coord2Cell: only the low word is kept", wide.X == 5);
	}

	// NeighborIndex
	Check("NeighborIndex: a plain step", AircraftTrackerClass::NeighborIndex(210, 1, -1) == 191);
	Check("NeighborIndex: no step", AircraftTrackerClass::NeighborIndex(210, 0, 0) == 210);
	Check("NeighborIndex: the column clamps at 0", AircraftTrackerClass::NeighborIndex(201, -2, 0) == 200);
	Check("NeighborIndex: the column clamps at 19", AircraftTrackerClass::NeighborIndex(218, 5, 0) == 219);
	Check("NeighborIndex: the row clamps at 0", AircraftTrackerClass::NeighborIndex(5, 0, -1) == 5);
	Check("NeighborIndex: the row clamps at 19", AircraftTrackerClass::NeighborIndex(385, 1, 3) == 386);
	Check("NeighborIndex: both at the corner", AircraftTrackerClass::NeighborIndex(399, 2, 2) == 399);

	static AircraftTrackerClass tracker;
	for (int list = 0; list < 400; ++list) {
		tracker.TrackerVectors[list / 20][list % 20].AddItem(Marker(list));
	}

	// DynamicVectorClass<TechnoClass *>::AddItem: grows by the increment,
	// refuses when full with no increment.
	{
		DynamicVectorClass<TechnoClass *> vector;
		Check("AddItem: an empty vector takes an item", vector.AddItem(Marker(1)) && vector.Count == 1 && vector.Capacity == 10);
		for (int i = 2; i <= 10; ++i) {
			vector.AddItem(Marker(i));
		}
		Check("AddItem: full at the capacity", vector.Count == 10 && vector.Capacity == 10);
		Check("AddItem: grows by the increment", vector.AddItem(Marker(11)) && vector.Count == 11 && vector.Capacity == 20 && vector.Items[10] == Marker(11) && vector.Items[0] == Marker(1));
		vector.SetCapacity(11, nullptr);
		vector.CapacityIncrement = 0;
		Check("AddItem: no increment, no growth", !vector.AddItem(Marker(12)) && vector.Count == 11);
		TechnoClass * fixed[2] = {};
		DynamicVectorClass<TechnoClass *> borrowed;
		borrowed.SetCapacity(2, fixed);
		Check("AddItem: borrowed storage takes what fits", borrowed.AddItem(Marker(1)) && borrowed.AddItem(Marker(2)) && fixed[1] == Marker(2));
		Check("AddItem: borrowed storage does not grow", !borrowed.AddItem(Marker(3)) && borrowed.Count == 2);
	}

	// AppendList: in order, behind what the vector holds.
	tracker.TrackerVectors[0][7].AddItem(Marker(7, 1));
	tracker.TrackerVectors[0][7].AddItem(Marker(7, 2));
	tracker.AppendList(3);
	tracker.AppendList(7);
	Check("AppendList: every item in order", tracker.CurrentVector.Count == 4 && tracker.CurrentVector.Items[0] == Marker(3) && tracker.CurrentVector.Items[1] == Marker(7) && tracker.CurrentVector.Items[2] == Marker(7, 1) && tracker.CurrentVector.Items[3] == Marker(7, 2));
	Check("AppendList: the list keeps its items", tracker.TrackerVectors[0][7].Count == 3);
	tracker.CurrentVector.Count = 0;

	// FillCurrentVector
	static CellClass cell;
	cell.MapCoords = CellStruct{210, 210};
	{
		int const expected[] = {210, 211, 190, 230, 209, 189, 229, 191, 231};
		tracker.FillCurrentVector(&cell, 25);
		Check("FillCurrentVector: range 25, the nine lists around", Holds(tracker, expected, 9));
		tracker.CurrentVector.Count = 0;
	}
	{
		int const expected[] = {
			210, 212, 211, 170, 190, 250, 230, 208, 209,
			189, 168, 188, 169,
			229, 248, 228, 249,
			191, 172, 192, 171,
			231, 252, 232, 251,
		};
		tracker.FillCurrentVector(&cell, 45);
		Check("FillCurrentVector: range 45, two lists per arm and the knight's moves", Holds(tracker, expected, 25));
		// Not emptied first: a second call appends.
		tracker.FillCurrentVector(&cell, 1);
		Check("FillCurrentVector: appends to what is there", tracker.CurrentVector.Count == 26 && tracker.CurrentVector.Items[25] == Marker(210));
		tracker.CurrentVector.Count = 0;
	}
	{
		// Range 65, seven lists across: gamemd 33 of the square's 49
		// (arms, diagonals, knight's moves); Library Delta 4 (Phobos 0.4)
		// all 49, row by row.
		tracker.FillCurrentVector(&cell, 65);
		Check("FillCurrentVector: range 65, 33 lists", tracker.CurrentVector.Count == 33);
		tracker.CurrentVector.Count = 0;
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		tracker.FillCurrentVector(&cell, 65);
		int square[49];
		int n = 0;
		for (int row = 7; row <= 13; ++row) {
			for (int column = 7; column <= 13; ++column) {
				square[n++] = column + row * 20;
			}
		}
		Check("delta4 FillCurrentVector: range 65, the square's 49 lists", Holds(tracker, square, 49));
		tracker.CurrentVector.Count = 0;
		// At the map's corner the square clamps onto the map.
		CellStruct const saved = cell.MapCoords;
		cell.MapCoords = CellStruct{5, 5};
		int const corner[] = {0, 1, 20, 21};
		tracker.FillCurrentVector(&cell, 25);
		Check("delta4 FillCurrentVector: the corner's square", Holds(tracker, corner, 4));
		tracker.CurrentVector.Count = 0;
		cell.MapCoords = saved;
		Library::Clear();
	}
	{
		// A range under 2 counts as 1: with one cell per list (bounds 20 by
		// 20) the range 0 reaches the neighbors like the range 1.
		MapClass::Instance.MapCoordBounds.Right = 20;
		MapClass::Instance.MapCoordBounds.Bottom = 20;
		cell.MapCoords = CellStruct{5, 5};
		int const expected[] = {105, 106, 85, 125, 104, 84, 124, 86, 126};
		tracker.FillCurrentVector(&cell, 0);
		Check("FillCurrentVector: range 0 counts as 1", Holds(tracker, expected, 9));
		tracker.CurrentVector.Count = 0;
		tracker.FillCurrentVector(&cell, -40);
		Check("FillCurrentVector: a negative range counts as 1", Holds(tracker, expected, 9));
		tracker.CurrentVector.Count = 0;

		// In the corner the arms that leave the map are empty (the far
		// cell clamps onto the home list), and so are their diagonals.
		cell.MapCoords = CellStruct{0, 0};
		int const corner[] = {0, 1, 20, 21};
		tracker.FillCurrentVector(&cell, 1);
		Check("FillCurrentVector: the corner has east, south and south-east", Holds(tracker, corner, 4));
		tracker.CurrentVector.Count = 0;

		// Uneven arms: at (1, 5) with range 3 the west arm has one list
		// (column 0), the others three; a diagonal is as long as its
		// shorter arm and the knight's moves need both arms over one.
		cell.MapCoords = CellStruct{1, 5};
		int const uneven[] = {
			101, 104, 103, 102, 41, 61, 81, 161, 141, 121, 100,
			80,                     // north-west: one step
			120,                    // south-west: one step
			82, 63, 44, 83, 62,     // north-east: three steps, then (2, -1) and (1, -2)
			122, 143, 164, 123, 142, // south-east
		};
		tracker.FillCurrentVector(&cell, 3);
		Check("FillCurrentVector: uneven arms", Holds(tracker, uneven, 23));
		tracker.CurrentVector.Count = 0;
	}

	MapClass::Instance.MapCoordBounds = savedBounds;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
