// The waypoint path's code between the functions (wave 25b): the
// waypoint's constructor 0x7636F0 and copy 0x763700, the path's loading
// constructor 0x7637D0 and plain destructor 0x7638C0 (the body the
// deleting destructor holds), the waypoint added 0x7639A0 (at its cell's
// centre, refused quietly on a closed path), set 0x763AF0 and removed
// 0x763B30. Expected values by hand from the pseudocode.
// VERIFIES 0x7636F0
// VERIFIES 0x763700
// VERIFIES 0x7637D0
// VERIFIES 0x7638C0
// VERIFIES 0x7639A0
// VERIFIES 0x763AF0
// VERIFIES 0x763B30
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

bool Is(WaypointClass const * waypoint, int x, int y, int third)
{
	return waypoint != nullptr && waypoint->X == x && waypoint->Y == y && waypoint->Unknown_08 == third;
}

void TestWaypoint()
{
	WaypointClass zero;
	Check("waypoint: all zero", zero.X == 0 && zero.Y == 0 && zero.Unknown_08 == 0);
	WaypointClass const some(300, -40, 9);
	WaypointClass copy(some);
	Check("waypoint: the three words copied", copy.X == 300 && copy.Y == -40 && copy.Unknown_08 == 9);
}

void TestAddSetRemove()
{
	WaypointPathClass path(2);
	// Added at the cell's centre: the lepton divided by 256 toward zero,
	// times 256, plus 128.
	Check("add: true", path.Add_Waypoint(WaypointClass(300, 600, 4)));
	Check("add: the cell's centre", path.Waypoints.Count == 1 && Is(path.GetWaypoint(0), 0x180, 0x280, 4));
	path.Add_Waypoint(WaypointClass(-300, 255, 5));
	Check("add: negative leptons toward zero", Is(path.GetWaypoint(1), -0x80, 0x80, 5));
	// The quotient goes through a short: cell 0x8001 wraps.
	path.Add_Waypoint(WaypointClass(0x8001 * 256, 0, 6));
	Check("add: the cell as a short", Is(path.GetWaypoint(2), -0x7FFF * 256 + 0x80, 0x80, 6));
	// A closed path (CurrentWaypointIndex set): nothing added, still true.
	path.CurrentWaypointIndex = 0;
	Check("add: closed, true", path.Add_Waypoint(WaypointClass(1000, 1000, 7)));
	Check("add: closed, not added", path.Waypoints.Count == 3);
	path.CurrentWaypointIndex = -1;

	// Set: copied over as it is (no centring); outside the count nothing.
	path.Set_Waypoint(1, WaypointClass(11, 22, 33));
	Check("set: copied as it is", Is(path.GetWaypoint(1), 11, 22, 33));
	path.Set_Waypoint(3, WaypointClass(1, 1, 1));
	path.Set_Waypoint(-1, WaypointClass(1, 1, 1));
	Check("set: outside, nothing", path.Waypoints.Count == 3 && Is(path.GetWaypoint(0), 0x180, 0x280, 4)
		&& Is(path.GetWaypoint(2), -0x7FFF * 256 + 0x80, 0x80, 6));

	// Remove: the later ones moved down; the loop index kept unless it is
	// the one removed or the last one goes.
	path.Add_Waypoint(WaypointClass(0, 0, 8)); // four: 4, 33, 6, 8
	path.CurrentWaypointIndex = 2;
	path.Remove_Waypoint(0);
	Check("remove: the first, the rest moved down", path.Waypoints.Count == 3 && Is(path.GetWaypoint(0), 11, 22, 33)
		&& Is(path.GetWaypoint(2), 0x80, 0x80, 8));
	Check("remove: another index kept", path.CurrentWaypointIndex == 2);
	path.Remove_Waypoint(2);
	Check("remove: the last clears the index", path.Waypoints.Count == 2 && path.CurrentWaypointIndex == -1);
	path.CurrentWaypointIndex = 0;
	path.Remove_Waypoint(0);
	Check("remove: the loop's own clears it", path.Waypoints.Count == 1 && path.CurrentWaypointIndex == -1
		&& Is(path.GetWaypoint(0), -0x7FFF * 256 + 0x80, 0x80, 6));
	path.CurrentWaypointIndex = 0;
	path.Remove_Waypoint(1);
	path.Remove_Waypoint(-1);
	Check("remove: outside, nothing", path.Waypoints.Count == 1 && path.CurrentWaypointIndex == 0);
	path.CurrentWaypointIndex = -1;
}

void TestNoInitAndDestroy()
{
	// The loading constructor writes nothing of the path's own: the
	// waypoints and the loop index stay as they are.
	WaypointPathClass path(3);
	path.Add_Waypoint(WaypointClass(256, 256, 1));
	path.CurrentWaypointIndex = 0;
	WaypointClass * const items = path.Waypoints.Items;
	path.ConstructNoInit();
	Check("no init: the waypoints kept", path.Waypoints.Count == 1 && path.Waypoints.Items == items
		&& Is(path.GetWaypoint(0), 0x180, 0x180, 1));
	Check("no init: the index kept", path.CurrentWaypointIndex == 0);

	// The destructor: out of Array.
	int const before = WaypointPathClass::Array.Count;
	WaypointPathClass * const made = new WaypointPathClass(4);
	made->Add_Waypoint(WaypointClass(0, 0, 0));
	Check("destructor: listed", WaypointPathClass::Array.Count == before + 1
		&& WaypointPathClass::Array.FindItemIndex(made) != -1);
	delete made;
	Check("destructor: out of Array", WaypointPathClass::Array.Count == before
		&& WaypointPathClass::Array.FindItemIndex(made) == -1);
}

} // namespace

int main()
{
	TestWaypoint();
	TestAddSetRemove();
	TestNoInitAndDestroy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_waypoint: all checks passed\n");
	return 0;
}
