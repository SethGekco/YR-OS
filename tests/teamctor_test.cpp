// VERIFIES 0x6F06E0 (TeamTypeClass::TeamTypeClass), VERIFIES 0x6E7E80
// (TaskForceClass::TaskForceClass), VERIFIES 0x6916B0
// (ScriptTypeClass::ScriptTypeClass), VERIFIES 0x691C00
// (ScriptTypeClass::FindOrAllocate), VERIFIES 0x6913C0
// (ScriptClass::ScriptClass), VERIFIES 0x6F20A0 (TeamTypeClass::WhatAmI),
// VERIFIES 0x6F20C0 (TeamTypeClass::GetArrayIndex), VERIFIES 0x6E87D0
// (TaskForceClass::WhatAmI), VERIFIES 0x691F70 (ScriptTypeClass::WhatAmI),
// VERIFIES 0x691F90 (ScriptTypeClass::GetArrayIndex), VERIFIES 0x691EC0
// (ScriptClass::WhatAmI) and VERIFIES 0x6F0440 (TeamClass::WhatAmI).
// Expected values read off the pseudocode.
#include "object/pointerexpirednotification.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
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
	int const typesBefore = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	TeamTypeClass team("01000010-G");
	Check("team type id", std::strcmp(team.ID, "01000010-G") == 0);
	Check("team type defaults", team.Group == -1 && team.VeteranLevel == 1 && !team.Loadable && !team.OnTransOnly
		&& team.Priority == 7 && team.Max == -1 && team.field_BC == 0 && team.MindControlDecision == 0
		&& team.Owner == nullptr && team.idxHouse == -1 && team.TechLevel == 0 && team.Tag == nullptr
		&& team.Waypoint == -1 && team.TransportWaypoint == -1 && team.cntInstances == 0
		&& team.ScriptType == nullptr && team.TaskForce == nullptr && team.IsGlobal == 0 && team.field_EC == 9
		&& team.field_F0 && !team.field_F1 && !team.AvoidThreats && !team.IonImmune
		&& !team.TransportsReturnOnUnload && team.AreTeamMembersRecruitable && !team.IsBaseDefense
		&& !team.OnlyTargetHouseEnemy);
	Check("team type registered", TeamTypeClass::Array.Count == 1 && TeamTypeClass::Array.Items[0] == &team
		&& team.ArrayIndex == 0 && team.GetArrayIndex() == 0
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == typesBefore + 1);
	TeamTypeClass second("01000011-G");
	Check("second team type", second.ArrayIndex == 1 && second.WhatAmI() == AbstractType::TeamType);
	Check("waypoint of a fresh type is undefined", team.Waypoint == -1);

	TaskForceClass force("01000020-G");
	Check("task force defaults", force.Group == -1 && force.CountEntries == 0 && !force.IsGlobal
		&& force.Entries[0].Amount == 0 && force.Entries[5].Type == nullptr
		&& TaskForceClass::Array.Count == 1 && TaskForceClass::Array.Items[0] == &force
		&& force.WhatAmI() == AbstractType::TaskForce);
	team.TaskForce = &force;
	Check("GetGroup falls back to the task force's", team.GetGroup() == -1);
	force.Group = 4;
	Check("task force group", team.GetGroup() == 4);

	ScriptTypeClass script("01000030-G");
	Check("script type defaults", !script.IsGlobal && script.ActionsCount == 0 && script.ArrayIndex == 0
		&& script.GetArrayIndex() == 0 && ScriptTypeClass::Array.Count == 1
		&& script.WhatAmI() == AbstractType::ScriptType);
	Check("FindOrAllocate finds, ignoring case", ScriptTypeClass::FindOrAllocate("01000030-g") == &script);
	Check("FindOrAllocate of none", ScriptTypeClass::FindOrAllocate("none") == nullptr
		&& ScriptTypeClass::FindOrAllocate("<NONE>") == nullptr);
	ScriptTypeClass * made = ScriptTypeClass::FindOrAllocate("01000031-G");
	Check("FindOrAllocate makes one", made != nullptr && made != &script && made->ArrayIndex == 1
		&& ScriptTypeClass::Array.Count == 2 && std::strcmp(made->ID, "01000031-G") == 0);

	ScriptClass live(&script);
	Check("script defaults", live.Type == &script && live.CurrentMission == -1 && live.unknown_28 == 0
		&& ScriptClass::Array.Count == 1 && ScriptClass::Array.Items[0] == &live
		&& live.WhatAmI() == AbstractType::Script);
	ScriptActionNode node;
	live.GetCurrentAction(&node);
	Check("no current action", node.Action == -1 && node.Argument == 0);

	TeamClass liveTeam;
	Check("team kind", liveTeam.WhatAmI() == AbstractType::Team);

	// The arrays point at this test's objects; emptied before they die.
	ScriptClass::Array.Clear();
	ScriptTypeClass::Array.Clear();
	TaskForceClass::Array.Clear();
	TeamTypeClass::Array.Clear();
	delete made;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
