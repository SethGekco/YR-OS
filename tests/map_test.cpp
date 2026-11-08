// VERIFIES 0x763980 (WaypointPathClass::GetWaypoint). Expected values read
// off the pseudocode.
#include "map/waypointpathclass.h"

#include <cstdio>

int main()
{
	int failures = 0;
	WaypointClass items[3] = {};
	WaypointPathClass path{};
	path.Waypoints_Items = items;
	path.Waypoints_Count = 3;

	if (path.GetWaypoint(0) != &items[0] || path.GetWaypoint(2) != &items[2]) {
		std::printf("FAIL in-range waypoints\n");
		++failures;
	}
	if (path.GetWaypoint(3) != nullptr || path.GetWaypoint(-1) != nullptr) {
		std::printf("FAIL out-of-range waypoints\n");
		++failures;
	}
	path.Waypoints_Count = 0;
	if (path.GetWaypoint(0) != nullptr) {
		std::printf("FAIL empty path\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
