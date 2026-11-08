#pragma once

#include "core/basicstructures.h"

class TaskForceClass;
class TeamClass;

// A team definition ([TeamTypes] of a map or the AI INI). Names from YRpp's
// TeamTypeClass.h; only the fields the converted methods read are declared.
// Converted from gamemd 0x6F1870 / 0x6F18A0 / 0x6F18E0 / 0x6F1F70.
// MERGE: the AbstractTypeClass base (0x98 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TeamTypeClass
{
public:
	// The group, or the task force's when it is -1 and there is a task force.
	int GetGroup() const;

	// The waypoint's cell from the scenario, or UndefinedTeamWaypointCell for
	// waypoint -1.
	void GetWaypoint(CellStruct * dest) const;
	void GetTransportWaypoint(CellStruct * dest) const;

	// The first live team of this type in TeamClass::Array, or null.
	TeamClass * FindFirstInstance() const;

	int Group;                  // +0x9C
	int Waypoint;               // +0xD4
	int TransportWaypoint;      // +0xD8
	TaskForceClass * TaskForce; // +0xE4
};

// (?) The cell handed out for waypoint -1: a zero-initialized global at
// 0xB0E9C8 that nothing in the pseudocode writes, so it stays (0, 0). Named by
// behavior, like UndefinedWaypointCell in scenario/scenarioclass.h.
extern CellStruct UndefinedTeamWaypointCell;
