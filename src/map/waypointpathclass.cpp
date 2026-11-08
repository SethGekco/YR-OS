#include "map/waypointpathclass.h"

// gamemd 0x763980 WaypointPathClass::GetWaypoint(int index) const
WaypointClass * WaypointPathClass::GetWaypoint(int index) const
{
	if (index >= 0 && index < Waypoints_Count) {
		return Waypoints_Items + index;
	}
	return nullptr;
}
