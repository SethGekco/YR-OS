// VERIFIES 0x41FD60 (AITriggerTypeClass::RegisterSuccess),
// VERIFIES 0x41FE20 (AITriggerTypeClass::RegisterFailure), VERIFIES 0x41E350
// (the INI constructor) and VERIFIES 0x41F490 (SaveToINIList). Expected values
// worked out by hand from the pseudocode with inputs whose arithmetic is
// exact in binary (quarters and halves), so the x87 chopping cannot move
// them; the one inexact step lands under the clamp.
#include "aitrigger/aitriggertypeclass.h"

#include "ini/iniclass.h"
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
	static RulesClass rules;
	rules.AITriggerSuccessWeightDelta = 5.0;
	rules.AITriggerFailureWeightDelta = -3.0;
	rules.AITriggerTrackRecordCoefficient = 2.0;
	RulesClass::Instance = &rules;

	AITriggerTypeClass trigger;
	trigger.Weight_Minimum = 0.0;
	trigger.Weight_Maximum = 100.0;

	// No record yet: the delta alone.
	trigger.RegisterSuccess();
	Check("first success: delta", trigger.Weight_Current == 5.0);
	Check("first success: counters", trigger.TimesExecuted == 1 && trigger.TimesCompleted == 1);

	// Record 1/1: (1.0 - 0.5) * 1 = 0.5 bonus.
	trigger.RegisterSuccess();
	Check("second success: bonus", trigger.Weight_Current == 10.5);
	Check("second success: counters", trigger.TimesExecuted == 2 && trigger.TimesCompleted == 2);

	// Record 2/2: the penalty would be positive, so it is zero.
	trigger.RegisterFailure();
	Check("failure with a good record: delta only", trigger.Weight_Current == 7.5);
	Check("failure: only registrations count", trigger.TimesExecuted == 2 && trigger.TimesCompleted == 3);

	// Record 2/4 after two more: even, no penalty; then 2/5 goes under the
	// minimum and is clamped.
	trigger.RegisterFailure();  // 2/3, positive -> 0: 4.5
	trigger.RegisterFailure();  // 2/4, exactly even -> 0: 1.5
	Check("two more failures", trigger.Weight_Current == 1.5 && trigger.TimesCompleted == 5);
	trigger.RegisterFailure();  // 2/5: -3 + 1.5 - 1.0 < 0
	Check("clamped to the minimum", trigger.Weight_Current == 0.0 && trigger.TimesCompleted == 6);

	// Record 2/6: the bonus would be negative, so it is zero.
	trigger.RegisterSuccess();
	Check("success with a poor record: delta only", trigger.Weight_Current == 5.0);
	Check("success counters", trigger.TimesExecuted == 3 && trigger.TimesCompleted == 7);

	// Clamped to the maximum.
	trigger.Weight_Current = 98.0;
	trigger.RegisterSuccess();  // 3/7 is below even: no bonus; 103 -> 100
	Check("clamped to the maximum", trigger.Weight_Current == 100.0);

	// An exact bonus: record 3/4 gives (0.75 - 0.5) * 4 = 1.0.
	AITriggerTypeClass good;
	good.Weight_Maximum = 100.0;
	good.TimesExecuted = 3;
	good.TimesCompleted = 4;
	good.RegisterSuccess();
	Check("exact bonus", good.Weight_Current == 6.0 && good.TimesExecuted == 4 && good.TimesCompleted == 5);

	// An exact penalty: record 1/4 gives (0.25 - 0.5) * 2.0 * 4 = -2.0; the
	// coefficient applies on this side only.
	AITriggerTypeClass poor;
	poor.Weight_Current = 10.0;
	poor.Weight_Minimum = -50.0;
	poor.Weight_Maximum = 100.0;
	poor.TimesExecuted = 1;
	poor.TimesCompleted = 4;
	poor.RegisterFailure();
	Check("exact penalty", poor.Weight_Current == 5.0 && poor.TimesExecuted == 1 && poor.TimesCompleted == 5);

	// The minimum clamp is tested after the delta, the maximum after that.
	AITriggerTypeClass narrow;
	narrow.Weight_Minimum = 20.0;
	narrow.Weight_Maximum = 10.0;  // inverted on purpose
	narrow.RegisterSuccess();      // 5 -> raised to 20 -> capped to 10
	Check("minimum then maximum", narrow.Weight_Current == 10.0);

	// Constructor
	{
		AITriggerTypeClass * trigger = new AITriggerTypeClass("ALPHA");
		Check("constructor: id and defaults", std::strcmp(trigger->ID, "ALPHA") == 0 && trigger->ConditionType == -1
			&& trigger->IsGlobal == 0 && trigger->OwnerHouseType == 0 && !trigger->IsEnabled && trigger->HouseIndex == -1
			&& trigger->SideIndex == 0 && trigger->TechLevel == 0 && trigger->Weight_Current == 1.0
			&& trigger->Weight_Minimum == 1.0 && trigger->Weight_Maximum == 1.0 && !trigger->IsForSkirmish
			&& !trigger->IsForBaseDefense && trigger->Enabled_Easy && trigger->Enabled_Normal && trigger->Enabled_Hard
			&& trigger->ConditionObject == nullptr && trigger->Team1 == nullptr && trigger->Team2 == nullptr
			&& trigger->TimesExecuted == 0 && trigger->TimesCompleted == 0);
		Check("constructor registers", AITriggerTypeClass::Array.Count == 1 && AITriggerTypeClass::Array.Items[0] == trigger);

		// SaveToINIList
		AITriggerTypeClass * global = new AITriggerTypeClass("BETA");
		global->IsGlobal = 1;
		global->IsEnabled = true;
		trigger->IsEnabled = true;
		INIClass ini;
		ini.WriteString("AITriggerTypes", "OLD", "Victim");
		ini.WriteString("Victim", "Key", "1");
		ini.WriteString("Keep", "Key", "1");
		AITriggerTypeClass::SaveToINIList(&ini, false);
		Check("the section named by the old value is removed (quirk)", ini.GetSection("Victim") == nullptr && ini.GetSection("Keep") != nullptr);
		// Since wave 12t slot 26 is AITriggerTypeClass::SaveToINI (0x41FB10):
		// each trigger writes its line into [AITriggerTypes], which was
		// emptied first.
		Check("[AITriggerTypes] itself is emptied", ini.GetKeyCount("AITriggerTypes") == 1
			&& !ini.ReadBool("AITriggerTypes", "OLD", false));
		char value[256];
		ini.ReadString("AITriggerTypes", "ALPHA", "", value, sizeof(value));
		Check("the local trigger saved itself", std::strcmp(value,
			"ALPHA,<none>,<none>,0,-1,<none>,0000000000000000000000000000000000000000000000000000000000000000,"
			"1.000000,1.000000,1.000000,0,0,0,0,<none>,1,1,1") == 0);
		ini.ReadString("AITriggerTypes", "BETA", "", value, sizeof(value));
		Check("the global one did not", value[0] == '\0');
		Check("the enable list has every trigger", ini.ReadBool("AITriggerTypesEnable", "ALPHA", false)
			&& ini.ReadBool("AITriggerTypesEnable", "BETA", false) && ini.GetKeyCount("AITriggerTypesEnable") == 2);
		ini.WriteString("AITriggerTypesEnable", "GAMMA", "yes");
		AITriggerTypeClass::SaveToINIList(&ini, true);
		ini.ReadString("AITriggerTypes", "BETA", "", value, sizeof(value));
		Check("the global pass saves the global trigger", std::strncmp(value, "BETA,<none>,", 12) == 0
			&& ini.GetKeyCount("AITriggerTypes") == 1);
		Check("the global pass leaves the enable list alone", ini.GetKeyCount("AITriggerTypesEnable") == 3);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
