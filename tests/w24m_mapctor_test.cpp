// Wave 24b middle: MapClass's constructor (0x565090): GScreenClass's part
// (the shake offsets 0, the redraw mode 2), the vectors empty with a
// growth step of 10, every crate's Location the cell 0,0 and LowestLevel
// 13. A map made on the heap over a zeroed block (the one map object is
// a static). Expected values by hand from the disassembly.
// VERIFIES 0x565090
#include "map/mapclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
bool Empty(DynamicVectorClass<T> const & vector)
{
	return vector.Items == nullptr && vector.Count == 0 && vector.Capacity == 0 && vector.CapacityIncrement == 10
		&& vector.IsInitialized && !vector.IsAllocated;
}

} // namespace

int main()
{
	void * const block = ::operator new(sizeof(MapClass));
	std::memset(block, 0, sizeof(MapClass));
	MapClass * const map = new (block) MapClass;
	Check("GScreenClass part: shakes 0, redraw mode 2", map->ScreenShakeX == 0 && map->ScreenShakeY == 0
		&& map->RedrawBitfield == 2);
	Check("ZoneConnections empty", Empty(map->ZoneConnections));
	Check("SubzoneTracking empty", Empty(map->SubzoneTracking[0]) && Empty(map->SubzoneTracking[1])
		&& Empty(map->SubzoneTracking[2]));
	Check("CellStructs1 empty", Empty(map->CellStructs1));
	Check("Cells: no storage, initialized, not allocated", map->Cells.Items == nullptr && map->Cells.Capacity == 0
		&& map->Cells.IsInitialized && !map->Cells.IsAllocated);
	bool nowhere = true;
	for (Crate const & crate : map->Crates) {
		nowhere = nowhere && crate.Location.X == 0 && crate.Location.Y == 0;
	}
	Check("every crate at the cell 0,0", nowhere);
	Check("LowestLevel 13", map->LowestLevel == 13);
	map->~MapClass();
	::operator delete(block);
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
