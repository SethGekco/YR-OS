#pragma once

#include "abstracttype/abstracttypeclass.h"

class INIClass;
class TeamTypeClass;
class TechnoTypeClass;

// An AI trigger ([AITriggerTypes] of the AI INI or a map): an
// AbstractTypeClass followed by the condition, the teams and the weight it
// is picked with. Names from YRpp's AITriggerTypeClass.h; only the fields
// the converted functions touch are declared (MERGE: LoadFromINI, the
// condition parser). The default constructor is the loading path (see
// AbstractTypeClass()).
class AITriggerTypeClass : public AbstractTypeClass
{
public:
	// Every AI trigger type: the DynamicVectorClass<AITriggerTypeClass*> at
	// 0xA8B200. The constructor appends to it.
	static DynamicVectorClass<AITriggerTypeClass *> Array;

	// A trigger named `id` with no condition (-1), no house (-1), weights of
	// 1.0, enabled for every difficulty but not itself enabled; appended to
	// Array.
	explicit AITriggerTypeClass(char const * id);
	AITriggerTypeClass() = default;

	// gamemd 0x41FFD0 AITriggerTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AITriggerType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x110).
	// gamemd 0x41FFE0 AITriggerTypeClass::Size() const
	int Size() const override { return 0x110; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Writes the triggers to the INI: the [AITriggerTypes] section is
	// emptied (and, quirk, every section named like one of its values),
	// then each trigger whose IsGlobal matches `global` saves itself. For
	// the local list [AITriggerTypesEnable] is rewritten as well, with
	// every trigger's IsEnabled.
	static void SaveToINIList(INIClass * ini, bool global);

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

	int ConditionType = -1;       // +0x98  YRpp: AITriggerCondition
	int IsGlobal = 0;             // +0x9C  belongs to the global AI INI list, not a map's
	int OwnerHouseType = 0;       // +0xA0  YRpp: AITriggerHouseType
	bool IsEnabled = false;       // +0xA4
	int HouseIndex = -1;          // +0xA8
	int SideIndex = 0;            // +0xAC
	int TechLevel = 0;            // +0xB0
	double Weight_Current = 0.0;  // +0xB8
	double Weight_Minimum = 0.0;  // +0xC0
	double Weight_Maximum = 0.0;  // +0xC8
	bool IsForSkirmish = false;   // +0xD0
	bool IsForBaseDefense = false; // +0xD1
	bool Enabled_Easy = false;    // +0xD2
	bool Enabled_Normal = false;  // +0xD3
	bool Enabled_Hard = false;    // +0xD4
	TechnoTypeClass * ConditionObject = nullptr; // +0xD8
	TeamTypeClass * Team1 = nullptr;             // +0xDC
	TeamTypeClass * Team2 = nullptr;             // +0xE0
	int Conditions[8] = {};       // +0xE4  YRpp: AITriggerConditionComparator[4] (operand, comparator)
	// YRpp's names. By what the two functions do, TimesExecuted counts the
	// successes and TimesCompleted every registration, success or failure.
	int TimesExecuted = 0;        // +0x104
	int TimesCompleted = 0;       // +0x108
};
