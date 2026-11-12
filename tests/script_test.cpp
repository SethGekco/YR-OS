// VERIFIES 0x691540
// VERIFIES 0x691590
// VERIFIES 0x6915A0
// VERIFIES 0x6915B0
// VERIFIES 0x691540 (ScriptClass::GetNextAction), 0x691590 (ClearMission),
// 0x6915A0 (SetMission), 0x6915B0 (HasNextMission). Expected values read off
// the pseudocode.
#include "team/scriptclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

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
	ScriptTypeClass type{};
	type.ActionsCount = 3;
	for (int i = 0; i < 50; ++i) {
		type.ScriptActions[i] = ScriptActionNode{100 + i, 200 + i};
	}
	ScriptClass script{};
	script.Type = &type;

	ScriptActionNode node{7, 7};
	script.CurrentMission = 0;
	script.GetNextAction(&node);
	Check("next after 0", node.Action == 101 && node.Argument == 201);
	script.CurrentMission = 1;
	script.GetNextAction(&node);
	Check("next after 1", node.Action == 102 && node.Argument == 202);
	script.CurrentMission = 2;
	script.GetNextAction(&node);
	Check("no next after the last", node.Action == -1 && node.Argument == 0);
	script.CurrentMission = -1;
	script.GetNextAction(&node);
	Check("next before the first", node.Action == 100 && node.Argument == 200);

	script.CurrentMission = 0;
	Check("has next: 0 -> 1", script.HasNextMission() && script.CurrentMission == 1);
	Check("has next: 1 -> 2", script.HasNextMission() && script.CurrentMission == 2);
	Check("has next: 2 -> 3 is past the end", !script.HasNextMission() && script.CurrentMission == 3);
	script.CurrentMission = -1;
	Check("has next: -1 -> 0", script.HasNextMission() && script.CurrentMission == 0);
	script.CurrentMission = -5;
	Check("has next: -5 -> -4 compares unsigned", !script.HasNextMission() && script.CurrentMission == -4);
	type.ActionsCount = -1;
	script.CurrentMission = 10;
	Check("negative count compares unsigned", script.HasNextMission() && script.CurrentMission == 11);
	type.ActionsCount = 3;

	Check("clear", script.ClearMission() && script.CurrentMission == -1);
	Check("set", script.SetMission(7) && script.CurrentMission == 7);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
