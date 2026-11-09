#include "aitrigger/aitriggertypeclass.h"

#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<AITriggerTypeClass *> AITriggerTypeClass::Array;

// gamemd 0x41E350 AITriggerTypeClass::AITriggerTypeClass(const char*)
AITriggerTypeClass::AITriggerTypeClass(char const * id)
	: AbstractTypeClass(id)
	, ConditionType(-1)
	, IsGlobal(0)
	, OwnerHouseType(0)
	, IsEnabled(false)
	, HouseIndex(-1)
	, SideIndex(0)
	, TechLevel(0)
	, Weight_Current(1.0)
	, Weight_Minimum(1.0)
	, Weight_Maximum(1.0)
	, IsForSkirmish(false)
	, IsForBaseDefense(false)
	, Enabled_Easy(true)
	, Enabled_Normal(true)
	, Enabled_Hard(true)
	, ConditionObject(nullptr)
	, Team1(nullptr)
	, Team2(nullptr)
	, TimesExecuted(0)
	, TimesCompleted(0)
{
	// The four condition comparators are zeroed (eight words); the vtable
	// pointers are stored; then DynamicVectorClass::AddItem, inlined.
	for (int & word : Conditions) {
		word = 0;
	}
	Array.AddItem(this);
}

// gamemd 0x41F490 AITriggerTypeClass::SaveToINIList(CCINIClass*, bool)
void AITriggerTypeClass::SaveToINIList(INIClass * ini, bool global)
{
	char const * const section = "AITriggerTypes";
	int const keys = ini->GetKeyCount(section);
	for (int i = 0; i < keys; ++i) {
		// Quirk: the value of each key (32 characters of it) is taken as a
		// section name and that section removed; the keys stay.
		char value[0x20];
		ini->ReadString(section, ini->GetKeyName(section, i), "", value, sizeof(value));
		ini->Clear(value, nullptr);
	}
	ini->Clear(section, nullptr);
	for (int i = 0; i < Array.Count; ++i) {
		AITriggerTypeClass * const trigger = Array.Items[i];
		if (trigger->IsGlobal == static_cast<int>(global)) {
			trigger->SaveToINI(ini); // vtable slot 26
		}
	}
	if (!global) {
		char const * const enable = "AITriggerTypesEnable";
		ini->Clear(enable, nullptr);
		for (int i = 0; i < Array.Count; ++i) {
			AITriggerTypeClass const * const trigger = Array.Items[i];
			ini->WriteBool(enable, trigger->ID, trigger->IsEnabled);
		}
	}
}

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

// gamemd 0x41E500 AITriggerTypeClass::GetClassID(ClassID *) const
long AITriggerTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xBA093524, 0x11D24CF4, 0x100026BC, 0x4DB08F4B.
	*id = ClassID{0xBA093524, 0x4CF4, 0x11D2, {0xBC, 0x26, 0x00, 0x10, 0x4B, 0x8F, 0xB0, 0x4D}};
	return 0;
}
