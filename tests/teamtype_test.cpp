// VERIFIES 0x6F1870
// VERIFIES 0x6F18A0
// VERIFIES 0x6F18E0
// VERIFIES 0x6F1F70
// VERIFIES 0x6F1870 (TeamTypeClass::GetGroup), 0x6F18A0 (GetWaypoint),
// 0x6F18E0 (GetTransportWaypoint), 0x6F1F70 (FindFirstInstance). Expected
// values read off the pseudocode.
#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TaskForceClass force{};
	force.Group = 9;
	TeamTypeClass type{};
	type.Group = 5;
	type.TaskForce = nullptr;
	Check("own group", type.GetGroup() == 5);
	type.Group = -1;
	Check("no group, no task force", type.GetGroup() == -1);
	type.TaskForce = &force;
	Check("task force's group", type.GetGroup() == 9);
	type.Group = -2;
	Check("-2 stays", type.GetGroup() == -2);

	static ScenarioClass scenario;  // static storage: the waypoints start zeroed
	scenario.Waypoints[3] = CellStruct{10, 20};
	scenario.Waypoints[4] = CellStruct{30, 40};
	ScenarioClass::Instance = &scenario;
	CellStruct cell{-1, -1};
	type.Waypoint = 3;
	type.GetWaypoint(&cell);
	Check("waypoint 3", cell.X == 10 && cell.Y == 20);
	type.Waypoint = -1;
	type.GetWaypoint(&cell);
	Check("no waypoint", cell.X == 0 && cell.Y == 0);
	cell = CellStruct{-1, -1};
	type.TransportWaypoint = 4;
	type.GetTransportWaypoint(&cell);
	Check("transport waypoint 4", cell.X == 30 && cell.Y == 40);
	type.TransportWaypoint = -1;
	type.GetTransportWaypoint(&cell);
	Check("no transport waypoint", cell.X == 0 && cell.Y == 0);

	TeamTypeClass other{};
	TeamClass t1{};
	t1.Type = &other;
	TeamClass t2{};
	t2.Type = &type;
	TeamClass t3{};
	t3.Type = &type;
	TeamClass * teams[3] = {&t1, &t2, &t3};
	TeamClass::ArrayItems = teams;
	TeamClass::ArrayCount = 3;
	Check("first instance", type.FindFirstInstance() == &t2);
	Check("other's instance", other.FindFirstInstance() == &t1);
	TeamClass::ArrayCount = 1;
	Check("no instance", type.FindFirstInstance() == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
