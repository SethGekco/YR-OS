// VERIFIES 0x691500 (ScriptClass::GetCurrentAction). Expected values read
// off the pseudocode.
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
	for (int i = 0; i < 50; ++i) {
		type.ScriptActions[i] = ScriptActionNode{100 + i, 200 + i};
	}
	ScriptClass script{};
	script.Type = &type;

	ScriptActionNode node{7, 7};
	script.CurrentMission = -1;
	script.GetCurrentAction(&node);
	Check("no mission", node.Action == -1 && node.Argument == 0);

	script.CurrentMission = 0;
	script.GetCurrentAction(&node);
	Check("mission 0", node.Action == 100 && node.Argument == 200);

	script.CurrentMission = 49;
	script.GetCurrentAction(&node);
	Check("mission 49", node.Action == 149 && node.Argument == 249);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
