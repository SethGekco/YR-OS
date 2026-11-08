// VERIFIES 0x68BCC0
// VERIFIES 0x68BD80
// VERIFIES 0x68BCC0 (ScenarioClass::GetWaypointCoords) and 0x68BD80
// (ScenarioClass::IsDefinedWaypoint). Expected values read off the
// pseudocode.
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	static ScenarioClass scenario;  // static storage: the waypoints start zeroed
	Check("sentinel is the zero cell", UndefinedWaypointCell.X == 0 && UndefinedWaypointCell.Y == 0);

	Check("unset waypoint", !scenario.IsDefinedWaypoint(5));
	scenario.Waypoints[5] = CellStruct{10, 20};
	Check("set waypoint", scenario.IsDefinedWaypoint(5));
	scenario.Waypoints[6] = CellStruct{0, 1};
	Check("Y alone makes it defined", scenario.IsDefinedWaypoint(6));
	scenario.Waypoints[7] = CellStruct{1, 0};
	Check("X alone makes it defined", scenario.IsDefinedWaypoint(7));
	scenario.Waypoints[701] = CellStruct{3, 3};
	Check("last index", scenario.IsDefinedWaypoint(701));
	Check("one past the end", !scenario.IsDefinedWaypoint(702));
	Check("negative", !scenario.IsDefinedWaypoint(-1));

	CellStruct cell{-1, -1};
	scenario.GetWaypointCoords(&cell, 5);
	Check("coords copied", cell.X == 10 && cell.Y == 20);
	scenario.GetWaypointCoords(&cell, 0);
	Check("unset coords are the sentinel", cell.X == 0 && cell.Y == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
