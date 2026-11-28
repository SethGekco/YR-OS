// VERIFIES 0x763980
// VERIFIES 0x763810
// VERIFIES 0x763BA0
// VERIFIES 0x763A50
// VERIFIES 0x763980 (WaypointPathClass::GetWaypoint), 0x763810 (the
// constructor), 0x763BA0 (GetWaypointAfter) and 0x763A50
// (WaypointExistsAt). Expected values read off the pseudocode and the
// disassembly of the vector's ID slot.
#include "map/waypointpathclass.h"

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

} // namespace

int main()
{
	// Constructor: slots 0..11 register in Array, others do not.
	WaypointPathClass stray(-1);
	WaypointPathClass stray2(12);
	Check("stray paths not in Array", WaypointPathClass::Array.Count == 0);
	Check("fresh path state", stray.CurrentWaypointIndex == -1 && stray.Waypoints.Count == 0
		&& stray.Waypoints.Items == nullptr && stray.Waypoints.CapacityIncrement == 10 && stray.Waypoints.IsInitialized);
	WaypointPathClass path(3);
	WaypointPathClass path2(0);
	Check("paths in Array", WaypointPathClass::Array.Count == 2
		&& WaypointPathClass::Array.Items[0] == &path && WaypointPathClass::Array.Items[1] == &path2);
	Check("WhatAmI", static_cast<int>(path.WhatAmI()) == 51);

	// Three waypoints, cells (1,2), (3,4), (5,6) in leptons.
	// The vector's SetCapacity (0x7642E0) builds its block all zero, so
	// the waypoints are filled in after it.
	path.Waypoints.SetCapacity(3, nullptr);
	WaypointClass * const items = path.Waypoints.Items;
	items[0] = WaypointClass{1 * 256 + 10, 2 * 256 + 20, 0};
	items[1] = WaypointClass{3 * 256, 4 * 256 + 255, 7};
	items[2] = WaypointClass{5 * 256 + 1, 6 * 256 + 1, 0};
	path.Waypoints.Count = 3;

	Check("in-range waypoints", path.GetWaypoint(0) == &items[0] && path.GetWaypoint(2) == &items[2]);
	Check("out-of-range waypoints", path.GetWaypoint(3) == nullptr && path.GetWaypoint(-1) == nullptr);

	// GetWaypointAfter: the next one; at the end, the loop index when set.
	Check("after the first", path.GetWaypointAfter(&items[0]) == &items[1]);
	Check("after the second", path.GetWaypointAfter(&items[1]) == &items[2]);
	Check("after the last without a loop", path.GetWaypointAfter(&items[2]) == nullptr);
	path.CurrentWaypointIndex = 1;
	Check("after the last loops", path.GetWaypointAfter(&items[2]) == &items[1]);
	path.CurrentWaypointIndex = 3;  // out of range: nothing
	Check("loop index out of range", path.GetWaypointAfter(&items[2]) == nullptr);
	path.CurrentWaypointIndex = -1;
	// A pointer before the array: the unsigned distance is huge, +1 wraps
	// to a negative int, nothing is found.
	Check("pointer before the array", path.GetWaypointAfter(&items[0] - 1) == nullptr);
	// Not initialized: the index is 0, so the second waypoint comes back
	// whatever the pointer.
	path.Waypoints.IsInitialized = false;
	Check("uninitialized vector", path.GetWaypointAfter(&items[2]) == &items[1]);
	path.Waypoints.IsInitialized = true;

	// WaypointExistsAt: same cell, any lepton offset; records the index.
	WaypointClass probe = {3 * 256 + 100, 4 * 256 + 1, 99};
	Check("exists at cell (3,4)", path.WaypointExistsAt(&probe) && path.CurrentWaypointIndex == 1);
	WaypointClass none = {3 * 256, 5 * 256, 0};
	Check("none at cell (3,5)", !path.WaypointExistsAt(&none) && path.CurrentWaypointIndex == 1);
	// Negative leptons divide toward zero: -1 is cell 0, -256 is cell -1.
	WaypointClass negative = {-1, -1, 0};
	WaypointClass origin = {0, 0, 0};
	path.Waypoints.Items[0] = origin;
	Check("negative leptons round toward zero", path.WaypointExistsAt(&negative) && path.CurrentWaypointIndex == 0);
	WaypointClass minusOne = {-256, -256, 0};
	Check("a whole negative cell differs", !path.WaypointExistsAt(&minusOne));

	// WaypointClass equality (the vector's value-based ID) compares all
	// three words.
	Check("waypoint equality", items[1] == WaypointClass{3 * 256, 4 * 256 + 255, 7}
		&& !(items[1] == WaypointClass{3 * 256, 4 * 256 + 255, 8}));
	Check("FindItemIndex uses it", path.Waypoints.FindItemIndex(WaypointClass{5 * 256 + 1, 6 * 256 + 1, 0}) == 2);

	path.Waypoints.SetCapacity(0);  // let go of the stack array
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
