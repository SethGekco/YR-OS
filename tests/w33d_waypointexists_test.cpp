// Wave 33d: WaypointPathClass::WaypointExistsAt reads the path's count
// first and answers false for an empty path without reading the waypoint,
// which HouseClass::SelectedPathWaypointExistsAt may pass as null.
// tools/oracle/match ran the house method with a null waypoint on a fresh
// path (2026-12-07): the executable answered, the conversion faulted.
//
// VERIFIES 0x763A50
#include "map/waypointpathclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Expect(char const * what, bool got, bool want)
{
	if (got != want) {
		std::printf("FAIL %s: %d, expected %d\n", what, got, want);
		++failures;
	}
}

} // namespace

int main()
{
	WaypointPathClass * path = new WaypointPathClass(20); // no slot: in no array
	Expect("empty path, null waypoint", path->WaypointExistsAt(nullptr), false);
	WaypointClass const there(0x1280, 0x0A40, 0);
	Expect("empty path", path->WaypointExistsAt(&there), false);

	path->Add_Waypoint(there); // stored at the cell's centre (0x1280, 0x0A80)
	WaypointClass const same_cell(0x12FF, 0x0A00, 7);
	WaypointClass const other_cell(0x1300, 0x0A00, 0);
	Expect("another cell", path->WaypointExistsAt(&other_cell), false);
	Expect("the same cell", path->WaypointExistsAt(&same_cell), true);
	if (path->CurrentWaypointIndex != 0) {
		std::printf("FAIL the found index: %d\n", path->CurrentWaypointIndex);
		++failures;
	}

	if (failures == 0)
		std::printf("w33d waypointexists: ok\n");
	return failures == 0 ? 0 : 1;
}
