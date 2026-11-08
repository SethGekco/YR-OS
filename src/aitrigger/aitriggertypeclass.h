#pragma once

#include "abstracttype/abstracttypeclass.h"

// An AI trigger ([AITriggerTypes] of the AI INI or a map): an
// AbstractTypeClass followed by the condition, the teams and the weight it
// is picked with. Only the weight bookkeeping is converted; names from
// YRpp's AITriggerTypeClass.h. The INI constructor (0x41E350) is not
// converted yet (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class AITriggerTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::AITriggerType; }

	// A team of this trigger finished its script: the weight rises by
	// [General] AITriggerSuccessWeightDelta plus a bonus for a record above
	// even (never below zero), clamped to [Weight_Minimum, Weight_Maximum];
	// both counters advance.
	void RegisterSuccess();

	// A team of this trigger failed: the weight changes by
	// AITriggerFailureWeightDelta plus a penalty for a record below even,
	// scaled by AITriggerTrackRecordCoefficient (never above zero), clamped
	// the same way; only TimesCompleted advances.
	void RegisterFailure();

	double Weight_Current = 0.0;  // +0xB8
	double Weight_Minimum = 0.0;  // +0xC0
	double Weight_Maximum = 0.0;  // +0xC8
	// YRpp's names. By what the two functions do, TimesExecuted counts the
	// successes and TimesCompleted every registration, success or failure.
	int TimesExecuted = 0;        // +0x104
	int TimesCompleted = 0;       // +0x108
};
