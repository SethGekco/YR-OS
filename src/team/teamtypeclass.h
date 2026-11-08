#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "core/basicstructures.h"

class TaskForceClass;
class TeamClass;

// A team definition ([TeamTypes] of a map or the AI INI): an
// AbstractTypeClass followed by the team keys. Names from YRpp's
// TeamTypeClass.h; only the fields the converted methods read are declared.
// Converted from gamemd 0x6F1870 / 0x6F18A0 / 0x6F18E0 / 0x6F1F70. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class TeamTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::TeamType; }

	// The group, or the task force's when it is -1 and there is a task force.
	int GetGroup() const;

	// The waypoint's cell from the scenario, or UndefinedTeamWaypointCell for
	// waypoint -1.
	void GetWaypoint(CellStruct * dest) const;
	void GetTransportWaypoint(CellStruct * dest) const;

	// The first live team of this type in TeamClass::Array, or null.
	TeamClass * FindFirstInstance() const;

	int Group = 0;                        // +0x9C
	int Waypoint = 0;                     // +0xD4
	int TransportWaypoint = 0;            // +0xD8
	TaskForceClass * TaskForce = nullptr; // +0xE4
};

// (?) The cell handed out for waypoint -1: a zero-initialized global at
// 0xB0E9C8 that nothing in the pseudocode writes, so it stays (0, 0). Named by
// behavior, like UndefinedWaypointCell in scenario/scenarioclass.h.
extern CellStruct UndefinedTeamWaypointCell;
