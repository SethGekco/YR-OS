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

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"

DynamicVectorClass<TeamTypeClass *> TeamTypeClass::Array;

// gamemd 0x6F06E0 TeamTypeClass::TeamTypeClass(const char*)
TeamTypeClass::TeamTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	ArrayIndex = -1;
	Group = -1;
	VeteranLevel = 1;
	// The sixteen flags from Loadable to OnTransOnly are cleared, which
	// the member initializers do.
	Priority = 7;
	Max = -1;
	field_BC = 0;
	MindControlDecision = 0;
	Owner = nullptr;
	idxHouse = -1;
	TechLevel = 0;
	Tag = nullptr;
	Waypoint = -1;
	TransportWaypoint = -1;
	cntInstances = 0;
	ScriptType = nullptr;
	TaskForce = nullptr;
	IsGlobal = 0;
	field_EC = 9;
	field_F0 = true;
	field_F1 = false;
	AvoidThreats = false;
	IonImmune = false;
	TransportsReturnOnUnload = false;
	AreTeamMembersRecruitable = true;
	IsBaseDefense = false;
	OnlyTargetHouseEnemy = false;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined), takes the index the search of
	// Array finds (-1 when the append failed) and appends to
	// NotifyInvalidType.
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this); // slot 4 of the vector
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
}
