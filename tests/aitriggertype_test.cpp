// VERIFIES 0x41FD60 (AITriggerTypeClass::RegisterSuccess) and
// VERIFIES 0x41FE20 (AITriggerTypeClass::RegisterFailure). Expected values
// worked out by hand from the pseudocode with inputs whose arithmetic is
// exact in binary (quarters and halves), so the x87 chopping cannot move
// them; the one inexact step lands under the clamp.
#include "aitrigger/aitriggertypeclass.h"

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

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
