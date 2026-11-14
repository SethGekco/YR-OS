// VERIFIES 0x5090A0 (HouseClass::FindFreePlanningPath (?))
// VERIFIES 0x763730 (WaypointPathClass::WaypointPathClass())
//
// Wave 14b, middle range: the free planning path and the default
// constructor of a path. Expected values by hand from the pseudocode.
#include "house/houseclass.h"

#include "housetype/housetypeclass.h"
#include "map/waypointpathclass.h"
#include "rules/rulesclass.h"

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

void TestDefaultPath()
{
	int const before = WaypointPathClass::Array.Count;
	WaypointPathClass * path = new WaypointPathClass();
	Check("default path: empty, no current waypoint", path->Waypoints.Count == 0 && path->CurrentWaypointIndex == -1);
	Check("default path: the vector grows by 10", path->Waypoints.CapacityIncrement == 10);
	Check("default path: joins Array", WaypointPathClass::Array.Count == before + 1
		&& WaypointPathClass::Array.Items[before] == path);

	// A full vector that may not grow (storage not its own) leaves it out.
	WaypointPathClass * storage[1] = {nullptr};
	DynamicVectorClass<WaypointPathClass *> & array = WaypointPathClass::Array;
	WaypointPathClass ** const savedItems = array.Items;
	int const savedCapacity = array.Capacity;
	int const savedCount = array.Count;
	bool const savedAllocated = array.IsAllocated;
	array.Items = storage;
	array.Capacity = 1;
	array.Count = 1;
	array.IsAllocated = false;
	WaypointPathClass * left = new WaypointPathClass();
	Check("default path: a full fixed vector leaves it out", array.Count == 1 && storage[0] == nullptr);
	array.Items = savedItems;
	array.Capacity = savedCapacity;
	array.Count = savedCount;
	array.IsAllocated = savedAllocated;
	(void)left; // never freed: the destructor is not converted
}

void TestFreePath()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;

	// No paths at all: slot 0 answers, a path was made and not kept.
	int const before = WaypointPathClass::Array.Count;
	Check("free path: none made yet, slot 0", house.FindFreePlanningPath() == 0);
	Check("free path: a path made, not kept", WaypointPathClass::Array.Count == before + 1
		&& house.PlanningPaths[0] == nullptr);

	// Slots 0 .. 2 with waypoints, slot 3 an empty path: 3, nothing made.
	// Paths of no slot (index -1: not in Array), never freed.
	WaypointPathClass * paths[12];
	for (int i = 0; i < 12; ++i) {
		paths[i] = new WaypointPathClass(-1);
		house.PlanningPaths[i] = paths[i];
	}
	for (int i = 0; i < 3; ++i) {
		paths[i]->Waypoints.AddItem(WaypointClass{256 * i, 512, 0});
	}
	int const after = WaypointPathClass::Array.Count;
	Check("free path: the first without waypoints", house.FindFreePlanningPath() == 3
		&& WaypointPathClass::Array.Count == after);

	// Slot 3 missing: answers 3 (a throwaway path) before slot 4.
	house.PlanningPaths[3] = nullptr;
	Check("free path: a missing slot answers", house.FindFreePlanningPath() == 3
		&& WaypointPathClass::Array.Count == after + 1 && house.PlanningPaths[3] == nullptr);
	house.PlanningPaths[3] = paths[3];

	// Every path with a waypoint: -1.
	for (int i = 3; i < 12; ++i) {
		paths[i]->Waypoints.AddItem(WaypointClass{256, 256 * i, 0});
	}
	Check("free path: all twelve in use, -1", house.FindFreePlanningPath() == -1);
	for (WaypointPathClass *& path : house.PlanningPaths) {
		path = nullptr;
	}
}

} // namespace

int main()
{
	RulesClass rules;
	RulesClass::Instance = &rules;
	TestDefaultPath();
	TestFreePath();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
