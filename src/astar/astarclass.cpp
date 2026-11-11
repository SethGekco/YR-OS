#include "astar/astarclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "tube/tubeclass.h"

#include <new>

AStarClass AStarClass::Instance; // 0x87E8B8

namespace {

// One table of `count` zeroed words. operator new of `count * 4` bytes in
// the executable, then a fill from the last word down: a negative count is
// a request for gigabytes that fails there, and the fill is skipped for a
// count of zero or less. A failed allocation gives no table here (the fill
// would write through null in the executable).
template <typename T>
T * New_Zeroed_Table(int count)
{
	if (count < 0) {
		return nullptr;
	}
	return new (std::nothrow) T[static_cast<unsigned>(count)]();
}

} // namespace

// gamemd 0x42C1C0 AStarClass::AllocateLevelTables() (?)
void AStarClass::AllocateLevelTables()
{
	// The counts are the three ints at MapClass +0x74, +0x78, +0x7C, read
	// again after each allocation.
	int const * const counts[3] = {
		&MapClass::Instance.unknown_74,
		&MapClass::Instance.unknown_78,
		&MapClass::Instance.unknown_7C,
	};
	for (int level = 0; level < 3; ++level) {
		if (LevelVisitedMarkers[level] != nullptr) {
			delete[] LevelVisitedMarkers[level];
		}
		LevelVisitedMarkers[level] = New_Zeroed_Table<int>(*counts[level]);

		if (OpenSetMarkers[level] != nullptr) {
			delete[] OpenSetMarkers[level];
		}
		OpenSetMarkers[level] = New_Zeroed_Table<int>(*counts[level]);

		// Filled with zero words like the other two (0.0f).
		if (GCostArray[level] != nullptr) {
			delete[] GCostArray[level];
		}
		GCostArray[level] = New_Zeroed_Table<float>(*counts[level]);
	}
}

// gamemd 0x429780 AStarClass::FollowFaces(CellStruct *, CellStruct const &, int, int const *) (?)
CellStruct * AStarClass::FollowFaces(CellStruct * result, CellStruct const & start, int count, int const * faces)
{
	CellStruct cell = start;
	for (int i = 0; i < count; ++i) {
		int const face = faces[i];
		if (face == 8) {
			// Through the tunnel under the cell: the tube's far end. The
			// tube index is not checked against the array in the
			// executable; an index the array does not have is "no tube"
			// here.
			int const tube = MapClass::Instance.GetCellAt(cell)->TubeIndex;
			if (tube != -1 && tube >= 0 && tube < TubeClass::Array.Count) {
				cell = TubeClass::Array.Items[tube]->ExitCell;
			} else {
				cell = CellStruct{0, 0};
			}
		} else if (face >= 0 && face < 8) {
			cell.X = static_cast<short>(cell.X + Unsorted::AdjacentCell[face].X);
			cell.Y = static_cast<short>(cell.Y + Unsorted::AdjacentCell[face].Y);
		}
		// Any other face reads past the eight offsets (0x89F688) in the
		// executable; here it moves nowhere.
	}
	*result = cell;
	return result;
}
