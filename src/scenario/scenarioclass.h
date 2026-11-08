#pragma once

#include "core/basicstructures.h"

// The current scenario. Only the waypoint table is declared; names from
// YRpp's ScenarioClass.h. Converted methods: gamemd 0x68BCC0 / 0x68BD80.
class ScenarioClass
{
public:
	static int const WaypointCount = 702;

	// Copies waypoint `index` to `dest`. The index is not checked.
	void GetWaypointCoords(CellStruct * dest, int index) const;

	// True when `index` is in range and the waypoint is not the "no waypoint"
	// cell.
	bool IsDefinedWaypoint(int index) const;

	CellStruct Waypoints[WaypointCount];  // +0x632
};

// (?) The cell a waypoint holds when it is not set: a zero-initialized global
// at 0xB05458 that nothing in the pseudocode writes, so it stays (0, 0).
// Named by behavior.
extern CellStruct UndefinedWaypointCell;
