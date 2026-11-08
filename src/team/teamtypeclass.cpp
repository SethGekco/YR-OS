#include "team/teamtypeclass.h"

#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"

CellStruct UndefinedTeamWaypointCell = {0, 0};

// gamemd 0x6F1870 TeamTypeClass::GetGroup() const
int TeamTypeClass::GetGroup() const
{
	int group = Group;
	// The test against -2 is redundant (a -2 is not -1); kept as written.
	if (group != -2 && group == -1 && TaskForce != nullptr) {
		group = TaskForce->Group;
	}
	return group;
}

// gamemd 0x6F18A0 TeamTypeClass::GetWaypoint(CellStruct * dest) const
void TeamTypeClass::GetWaypoint(CellStruct * dest) const
{
	if (Waypoint == -1) {
		*dest = UndefinedTeamWaypointCell;
		return;
	}
	ScenarioClass::Instance->GetWaypointCoords(dest, Waypoint);
}

// gamemd 0x6F18E0 TeamTypeClass::GetTransportWaypoint(CellStruct * dest) const
void TeamTypeClass::GetTransportWaypoint(CellStruct * dest) const
{
	if (TransportWaypoint == -1) {
		*dest = UndefinedTeamWaypointCell;
		return;
	}
	ScenarioClass::Instance->GetWaypointCoords(dest, TransportWaypoint);
}

// gamemd 0x6F1F70 TeamTypeClass::FindFirstInstance() const
TeamClass * TeamTypeClass::FindFirstInstance() const
{
	for (int i = 0; i < TeamClass::ArrayCount; ++i) {
		TeamClass * team = TeamClass::ArrayItems[i];
		if (team->Type == this) {
			return team;
		}
	}
	return nullptr;
}
