#include "aitrigger/aitriggertypeclass.h"

#include "rules/rulesclass.h"
#include "runtime/fpu.h"

// gamemd 0x41FD60 AITriggerTypeClass::RegisterSuccess()
void AITriggerTypeClass::RegisterSuccess()
{
	int const registrations = TimesCompleted;
	double bonus = 0.0;
	if (registrations > 0) {
		// (successes / registrations - 0.5) * registrations: how far the
		// record stands above even, in registrations; negative becomes zero.
		// Quirk: unlike RegisterFailure this side does not apply
		// AITriggerTrackRecordCoefficient.
		bonus = FPU::Chop_Multiply(
			FPU::Chop_Subtract(FPU::Chop_Divide(static_cast<double>(TimesExecuted), static_cast<double>(registrations)), 0.5),
			static_cast<double>(registrations));
		if (bonus < 0.0) {
			bonus = 0.0;
		}
	}
	// (delta + current) + bonus, in the original's order.
	Weight_Current = FPU::Chop_Add(FPU::Chop_Add(RulesClass::Instance->AITriggerSuccessWeightDelta, Weight_Current), bonus);
	if (Weight_Current < Weight_Minimum) {
		Weight_Current = Weight_Minimum;
	}
	if (Weight_Maximum < Weight_Current) {
		Weight_Current = Weight_Maximum;
	}
	++TimesExecuted;
	TimesCompleted = registrations + 1;
}

// gamemd 0x41FE20 AITriggerTypeClass::RegisterFailure()
void AITriggerTypeClass::RegisterFailure()
{
	int const registrations = TimesCompleted;
	double penalty = 0.0;
	if (registrations > 0) {
		// ((successes / registrations - 0.5) * coefficient) * registrations;
		// positive becomes zero.
		penalty = FPU::Chop_Multiply(
			FPU::Chop_Multiply(
				FPU::Chop_Subtract(FPU::Chop_Divide(static_cast<double>(TimesExecuted), static_cast<double>(registrations)), 0.5),
				RulesClass::Instance->AITriggerTrackRecordCoefficient),
			static_cast<double>(registrations));
		if (0.0 < penalty) {
			penalty = 0.0;
		}
	}
	Weight_Current = FPU::Chop_Add(FPU::Chop_Add(RulesClass::Instance->AITriggerFailureWeightDelta, Weight_Current), penalty);
	if (Weight_Current < Weight_Minimum) {
		Weight_Current = Weight_Minimum;
	}
	if (Weight_Maximum < Weight_Current) {
		Weight_Current = Weight_Maximum;
	}
	TimesCompleted = registrations + 1;
}
