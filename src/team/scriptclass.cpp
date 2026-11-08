#include "team/scriptclass.h"

// gamemd 0x691500 ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
void ScriptClass::GetCurrentAction(ScriptActionNode * buffer) const
{
	int mission = CurrentMission;
	if (mission == -1) {
		buffer->Action = -1;
		buffer->Argument = 0;
		return;
	}
	// Unchecked index, as in the original.
	*buffer = Type->ScriptActions[mission];
}
