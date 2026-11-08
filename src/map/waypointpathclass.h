#pragma once

// One waypoint of a planning path, 12 bytes; its fields are not touched here.
struct WaypointClass
{
	int Unknown_00;  // +0x00
	int Unknown_04;  // +0x04
	int Unknown_08;  // +0x08
};
static_assert(sizeof(WaypointClass) == 0xC);

// A path of waypoints (waypoint-mode planning). Names from YRpp's
// WaypointPathClass.h; the two words of the embedded
// DynamicVectorClass<WaypointClass> Waypoints (at +0x28) that GetWaypoint
// reads are declared.
// MERGE: the AbstractClass base belongs to the 0x401000-0x5fffff conversion.
class WaypointPathClass
{
public:
	// &Waypoints[index], or null when the index is out of range.
	WaypointClass * GetWaypoint(int index) const;

	WaypointClass * Waypoints_Items;  // +0x2C DynamicVectorClass::Items
	int Waypoints_Count;              // +0x38 DynamicVectorClass::Count
};
