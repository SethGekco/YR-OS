#include "map/waypointpathclass.h"

DynamicVectorClass<WaypointPathClass *> WaypointPathClass::Array;

// gamemd 0x763810 WaypointPathClass::WaypointPathClass(int index)
WaypointPathClass::WaypointPathClass(int index)
	: AbstractClass()
	, CurrentWaypointIndex(-1)
	, Waypoints()  // empty, increment 10, as the inlined vector constructor leaves it
{
	if (index < 0 || index > 11) {
		return;
	}
	// The inlined DynamicVectorClass::AddItem: the path is dropped when the
	// vector is full and may not grow.
	Array.AddItem(this);
}

// gamemd 0x763980 WaypointPathClass::GetWaypoint(int index) const
WaypointClass * WaypointPathClass::GetWaypoint(int index) const
{
	if (index >= 0 && index < Waypoints.Count) {
		return Waypoints.Items + index;
	}
	return nullptr;
}

// gamemd 0x763BA0 WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
WaypointClass * WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
{
	// DynamicVectorClass<WaypointClass>::ID(WaypointClass const *) (vtable
	// slot 5, 0x763F30, no pseudocode): the byte distance from Items
	// divided by 12, unsigned; 0 while the vector is not initialized.
	unsigned index = 0;
	if (Waypoints.IsInitialized) {
		index = static_cast<unsigned>(
			reinterpret_cast<char const *>(waypoint) - reinterpret_cast<char const *>(Waypoints.Items)) / sizeof(WaypointClass);
	}
	int next = static_cast<int>(index) + 1;
	if (CurrentWaypointIndex != -1 && next == Waypoints.Count) {
		next = CurrentWaypointIndex;
	}
	if (next >= 0 && next < Waypoints.Count) {
		return Waypoints.Items + next;
	}
	return nullptr;
}

// gamemd 0x763A50 WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
bool WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
{
	// Leptons to cells: divided by 256 toward zero, compared as shorts.
	short const x = static_cast<short>(waypoint->X / 256);
	short const y = static_cast<short>(waypoint->Y / 256);
	for (int i = 0; i < Waypoints.Count; ++i) {
		WaypointClass const & candidate = Waypoints.Items[i];
		if (static_cast<short>(candidate.X / 256) == x && static_cast<short>(candidate.Y / 256) == y) {
			CurrentWaypointIndex = i;
			return true;
		}
	}
	return false;
}
