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

#include "house/houseclass.h"
#include "session/sessionclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

namespace {

// The count of `object` among what `house` has on the map: the Active
// counter of its kind (HouseClass +0x558C aircraft, +0x5550 buildings,
// +0x5578 infantry, +0x5564 vehicles) at the type's array index, which is
// fetched (slot 16) before the kind is looked at (slot 11).
int Active_Count(HouseClass * house, TechnoTypeClass const * object)
{
	if (object == nullptr) {
		return 0;
	}
	int const index = object->GetArrayIndex();
	switch (object->WhatAmI()) {
	case AbstractType::AircraftType:
		return house->ActiveAircraftTypes.GetItemCount(index);
	case AbstractType::BuildingType:
		return house->ActiveBuildingTypes.GetItemCount(index);
	case AbstractType::InfantryType:
		return house->ActiveInfantryTypes.GetItemCount(index);
	case AbstractType::UnitType:
		return house->ActiveUnitTypes.GetItemCount(index);
	default:
		return 0;
	}
}

// The comparison both tests end with (a jump table over the operator).
bool Compare(int count, int operand, int comparator)
{
	switch (comparator) {
	case 0:
		return count < operand;
	case 1:
		return count <= operand;
	case 2:
		return count == operand;
	case 3:
		return count >= operand;
	case 4:
		return count > operand;
	case 5:
		return count != operand;
	default:
		return false;
	}
}

} // namespace

// gamemd 0x41EAF0 AITriggerTypeClass::EnemyHouseOwns(HouseClass*, HouseClass*)
bool AITriggerTypeClass::EnemyHouseOwns(HouseClass *, HouseClass * enemy) const
{
	if (enemy == nullptr) {
		return false;
	}
	return Compare(Active_Count(enemy, ConditionObject), Conditions[0], Conditions[1]);
}

// gamemd 0x41EE90 AITriggerTypeClass::OwnerHouseOwns(HouseClass*, HouseClass*)
bool AITriggerTypeClass::OwnerHouseOwns(HouseClass * owner, HouseClass *) const
{
	if (owner == nullptr) {
		return false;
	}
	return Compare(Active_Count(owner, ConditionObject), Conditions[0], Conditions[1]);
}

// gamemd 0x41F2E0 AITriggerTypeClass::LoadFromINIList(CCINIClass*)
void AITriggerTypeClass::LoadFromINIList(INIClass * ini, int global)
{
	char const * const section = "AITriggerTypes";
	int const keys = ini->GetKeyCount(section);
	for (int i = 0; i < keys; ++i) {
		char const * const id = ini->GetKeyName(section, i);
		// FindOrAllocate, inlined.
		AITriggerTypeClass * trigger = nullptr;
		if (Game_stricmp("<none>", id) != 0 && Game_stricmp("none", id) != 0) {
			for (int k = 0; k < Array.Count; ++k) {
				if (Game_stricmp(Array.Items[k]->ID, id) == 0) {
					trigger = Array.Items[k];
					break;
				}
			}
			if (trigger == nullptr) {
				trigger = new AITriggerTypeClass(id);
			}
			trigger->LoadFromINI(ini); // vtable slot 25
			trigger->IsGlobal = global;
		}
		// The original sets IsEnabled without looking at the pointer: a
		// global list with a key named "<none>" or "none" writes to address
		// 0xA4 and crashes. Nothing is written here.
		if (global == 1 && trigger != nullptr) {
			trigger->IsEnabled = true;
		}
	}
	if (global != 0) {
		return;
	}
	char const * const enable = "AITriggerTypesEnable";
	int const enables = ini->GetKeyCount(enable);
	for (int i = 0; i < enables; ++i) {
		char const * const id = ini->GetKeyName(enable, i);
		for (int k = 0; k < Array.Count; ++k) {
			if (Game_stricmp(Array.Items[k]->ID, id) == 0) {
				AITriggerTypeClass * const trigger = Array.Items[k];
				if (trigger != nullptr) {
					// Outside a campaign (GameMode 0) the value is read and
					// ignored: every listed trigger is switched on.
					bool const on = ini->ReadBool(enable, id, false);
					trigger->IsEnabled = on || SessionClass::Instance.GameMode != 0;
				}
				break;
			}
		}
	}
}

#include "game/globals.h"
#include "super/superclass.h"

namespace {

// The body the two "charged" tests share but for the kind they look for.
bool Super_Nearly_Ready(HouseClass * house, int kind)
{
	if (house == nullptr) {
		return false;
	}
	for (int i = 0; i < house->Supers.Count; ++i) {
		// Neither the weapon nor its type is checked during the search;
		// the weapon found is then tested against null all the same.
		if (house->Supers.Items[i]->Type->Type != kind) {
			continue;
		}
		SuperClass const * const super = house->Supers.Items[i];
		if (super == nullptr || !super->IsPresent) {
			return false;
		}
		// The recharge timer's time left, inlined.
		int left = super->RechargeTimer.TimeLeft;
		if (super->RechargeTimer.StartTime != -1) {
			int const elapsed = Unsorted::CurrentFrame - super->RechargeTimer.StartTime;
			left = elapsed < left ? left - elapsed : 0;
		}
		int const total = super->GetRechargeTime();
		if (total == 0) {
			// left / 0 on the x87: +infinity or NaN never passes the
			// comparison below, -infinity always does.
			return left < 0;
		}
		// fild, fild, fdiv; 1.0f - percent; fcompp: yes unless the limit
		// is below the ratio (or the comparison is unordered).
		double const ratio = FPU::Chop_Divide(static_cast<double>(left), static_cast<double>(total));
		double const limit = FPU::Chop_Subtract(1.0, static_cast<double>(RulesClass::Instance->AIMinorSuperReadyPercent));
		return limit >= ratio;
	}
	return false;
}

} // namespace

// gamemd 0x41F230 AITriggerTypeClass::HouseCredits(HouseClass*, HouseClass*)
bool AITriggerTypeClass::HouseCredits(HouseClass *, HouseClass * enemy) const
{
	if (enemy == nullptr) {
		return false;
	}
	// Slot 6 of the IHouse interface at +0x24 of the house.
	return Compare(static_cast<int>(enemy->Available_Money()), Conditions[0], Conditions[1]);
}

// gamemd 0x41F0D0 AITriggerTypeClass::IronCurtainCharged(HouseClass*, HouseClass*)
bool AITriggerTypeClass::IronCurtainCharged(HouseClass * owner, HouseClass *) const
{
	return Super_Nearly_Ready(owner, 1);
}

// gamemd 0x41F180 AITriggerTypeClass::ChronoSphereCharged(HouseClass*, HouseClass*)
bool AITriggerTypeClass::ChronoSphereCharged(HouseClass * owner, HouseClass *) const
{
	return Super_Nearly_Ready(owner, 3);
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AITriggerTypeClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF6C0 VectorClass<AITriggerTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4EF710 DynamicVectorClass<AITriggerTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AITriggerTypeClass *>::~VectorClass();
// gamemd 0x4E9920 VectorClass<AITriggerTypeClass *>::operator==(VectorClass<AITriggerTypeClass *> const &) const
template bool VectorClass<AITriggerTypeClass *>::operator==(VectorClass<AITriggerTypeClass *> const &) const;
// gamemd 0x4E9960 VectorClass<AITriggerTypeClass *>::SetCapacity(int, AITriggerTypeClass * *)
template bool VectorClass<AITriggerTypeClass *>::SetCapacity(int, AITriggerTypeClass * *);
// gamemd 0x4E9AA0 DynamicVectorClass<AITriggerTypeClass *>::SetCapacity(int, AITriggerTypeClass * *)
template bool DynamicVectorClass<AITriggerTypeClass *>::SetCapacity(int, AITriggerTypeClass * *);
// gamemd 0x4E9A10 VectorClass<AITriggerTypeClass *>::Clear()
template void VectorClass<AITriggerTypeClass *>::Clear();
// gamemd 0x4E83B0 DynamicVectorClass<AITriggerTypeClass *>::Clear()
template void DynamicVectorClass<AITriggerTypeClass *>::Clear();
// gamemd 0x4E9A40 VectorClass<AITriggerTypeClass *>::FindItemIndex(AITriggerTypeClass * const &) const
template int VectorClass<AITriggerTypeClass *>::FindItemIndex(AITriggerTypeClass * const &) const;
// gamemd 0x4E9B50 DynamicVectorClass<AITriggerTypeClass *>::FindItemIndex(AITriggerTypeClass * const &) const
template int DynamicVectorClass<AITriggerTypeClass *>::FindItemIndex(AITriggerTypeClass * const &) const;
// gamemd 0x4E9A80 VectorClass<AITriggerTypeClass *>::GetItemIndex(AITriggerTypeClass * const *) const
// gamemd 0x4E83E0 VectorClass<AITriggerTypeClass *>::GetItemIndex(AITriggerTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AITriggerTypeClass *>::GetItemIndex(AITriggerTypeClass * const *) const;
// gamemd 0x4E8400 VectorClass<AITriggerTypeClass *>::GetItem(int) const
template AITriggerTypeClass * VectorClass<AITriggerTypeClass *>::GetItem(int) const;
