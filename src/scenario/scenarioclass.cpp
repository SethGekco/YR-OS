#include "scenario/scenarioclass.h"

CellStruct UndefinedWaypointCell = {0, 0};

// gamemd 0x68BCC0 ScenarioClass::GetWaypointCoords(CellStruct * dest, int index) const
void ScenarioClass::GetWaypointCoords(CellStruct * dest, int index) const
{
	// No range check in the original either.
	*dest = Waypoints[index];
}

// gamemd 0x68BD80 ScenarioClass::IsDefinedWaypoint(int index) const
bool ScenarioClass::IsDefinedWaypoint(int index) const
{
	if (index < WaypointCount && index >= 0) {
		CellStruct const & cell = Waypoints[index];
		if (cell.X != UndefinedWaypointCell.X || cell.Y != UndefinedWaypointCell.Y) {
			return true;
		}
	}
	return false;
}

ScenarioClass * ScenarioClass::Instance = nullptr;
