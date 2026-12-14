#include "aitrigger/aitriggertypeclass.h"

#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4E64E0 AITriggerTypeClass::Array initializer (?)
// gamemd 0x4E6520 AITriggerTypeClass::Array exit routine (?)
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
long OPENYR_SYSTEM_CALL AITriggerTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xBA093524, 0x11D24CF4, 0x100026BC, 0x4DB08F4B.
	*id = ClassIds::AITriggerType;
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
		// LIBRARY Delta3 (Phobos 0.3): building upgrades counted.
		return Library::Points ? Library::Delta3::Building_Count(house, object, house->ActiveBuildingTypes.GetItemCount(index))
			: house->ActiveBuildingTypes.GetItemCount(index);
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

// gamemd 0x41F030 AITriggerTypeClass::EnemyYellowPower(HouseClass *, HouseClass *) const (?)
bool AITriggerTypeClass::EnemyYellowPower(HouseClass *, HouseClass * enemy) const
{
	if (enemy == nullptr) {
		return false;
	}
	// The enemy's IHouse (+0x24): Power_Drain (slot 9) first, then
	// Power_Output (slot 8).
	long const drain = enemy->Power_Drain();   // 0x4F6A10
	long const output = enemy->Power_Output(); // 0x4F6A00
	int const surplus = static_cast<int>(static_cast<unsigned>(output) - static_cast<unsigned>(drain));
	return static_cast<double>(surplus) < 100.0; // 0x7E2AC0
}

// gamemd 0x41F080 AITriggerTypeClass::EnemyRedPower(HouseClass *, HouseClass *) const (?)
bool AITriggerTypeClass::EnemyRedPower(HouseClass *, HouseClass * enemy) const
{
	if (enemy == nullptr) {
		return false;
	}
	long const drain = enemy->Power_Drain();   // 0x4F6A10
	long const output = enemy->Power_Output(); // 0x4F6A00
	int const surplus = static_cast<int>(static_cast<unsigned>(output) - static_cast<unsigned>(drain));
	return static_cast<double>(surplus) < 0.0; // 0x7E2800
}

// gamemd 0x41FD30 AITriggerTypeClass::SetConditionObject(TechnoTypeClass *) (?)
void AITriggerTypeClass::SetConditionObject(TechnoTypeClass * object)
{
	ConditionObject = object; // +0xD8
}

// gamemd 0x41FD40 AITriggerTypeClass::SetTeam1(TeamTypeClass *) (?)
void AITriggerTypeClass::SetTeam1(TeamTypeClass * team)
{
	Team1 = team; // +0xDC
}

// gamemd 0x41FD50 AITriggerTypeClass::SetTeam2(TeamTypeClass *) (?)
void AITriggerTypeClass::SetTeam2(TeamTypeClass * team)
{
	Team2 = team; // +0xE0
}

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

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "text/strtrim.h"
#include "trigger/triggerimage.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// [General] UseMinDefenseRule (RulesClass +0x17F3) and the first entry of
// MinimumAIDefensiveTeams for a difficulty (the TypeList<int> at +0x1390,
// its items at +0x1394).
bool Min_Defense_Rule_Applies(RulesClass const * rules, HouseClass const * owner)
{
	return rules->UseMinDefenseRule
		&& owner->BaseDefenseTeamCount < rules->MinimumAIDefensiveTeams.Items[owner->AIDifficulty];
}

// ScenarioClass +0x34B4 (YRpp IgnoreGlobalAITriggers), compared with 1.
bool Ignores_Global_AI_Triggers(ScenarioClass const * scenario)
{
	return static_cast<int>(scenario->IgnoreGlobalAITriggers) == 1;
}

// The x87 compare of a whole number against a double constant: exact, so
// the language's comparison gives the same answer.
bool Below(int value, double limit)
{
	return static_cast<double>(value) < limit;
}

// A byte of the comparator block (+0xE4, 32 bytes), little-endian in the
// eight words as in the executable.
void Set_Condition_Byte(int * words, unsigned index, unsigned char value)
{
	unsigned word = static_cast<unsigned>(words[index / 4]);
	unsigned const shift = (index % 4) * 8;
	word = (word & ~(0xFFu << shift)) | (static_cast<unsigned>(value) << shift);
	words[index / 4] = static_cast<int>(word);
}

unsigned char Condition_Byte(int const * words, unsigned index)
{
	return static_cast<unsigned char>(static_cast<unsigned>(words[index / 4]) >> ((index % 4) * 8));
}

// isspace (0x7C99E1) in the "C" locale.
bool Is_Space(char c)
{
	return c == ' ' || (c >= '\t' && c <= '\r');
}

// A name field of the line: strncpy of 0x18 characters into a buffer whose
// 24th byte is then cleared (at most 23 kept), trimmed (0x727CF0).
void Name_Field(char * buffer, char const * token)
{
	std::strncpy(buffer, token, 0x18); // 0x7C91D0
	buffer[0x17] = '\0';
	strtrim(buffer);
}

// The team a name field names: none for "<none>" (0x818114), otherwise
// TeamTypeClass::FindByNameOrID (0x6F0FC0).
TeamTypeClass * Team_Field(char const * token)
{
	char name[0x18];
	Name_Field(name, token);
	if (Game_stricmp(name, "<none>") == 0) {
		return nullptr;
	}
	return TeamTypeClass::FindByNameOrID(name);
}

// The weights: atof (0x7C9D66, the host's strtod: the integer part the
// truncation keeps is the same for the numbers AI files hold), truncated
// by _ftol (0x7C5F00) and the low 32 bits loaded back unsigned (fild
// QWORD of the dword and a zero dword): a weight is read as a whole
// number, a negative one as a number near 2^32.
double Weight_Field(char const * token)
{
	return static_cast<double>(static_cast<unsigned>(FPU::Ftol(FPU::Atof(token))));
}

// The task force's highest tech level (0x6E8780) of a team type; the
// executable reads the task force unchecked (a team without one faults).
int Team_Tech_Level(TeamTypeClass const * team, int level)
{
	if constexpr (Fixes::Enabled) {
		// FIX AITriggerTeamNoTaskForce: the executable asks a team
		// type's null task force for its tech level (a fault); this
		// leaves the level as it is.
		if (team->TaskForce == nullptr) {
			return level;
		}
	}
	int const forces = team->TaskForce->GetTechLevel();
	return level <= forces ? forces : level;
}

} // namespace

// gamemd 0x41E540 AITriggerTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AITriggerTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// AbstractTypeClass's no-init constructor in place, then the vtables
	// again (the language's part).
	ConstructNoInit(); // 0x410960
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ConditionObject)); // +0xD8; 0x6CF240 on 0xB0C110
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Team1));           // +0xDC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Team2));           // +0xE0
	return 0;
}

// gamemd 0x41E5C0 AITriggerTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL AITriggerTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

// gamemd 0x41E5E0 AITriggerTypeClass::ComputeCRC(CRCEngine &) const
void AITriggerTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ConditionType);  // +0x98
	crc(IsGlobal);       // +0x9C
	crc(OwnerHouseType); // +0xA0
	crc(HouseIndex);     // +0xA8
	crc(TechLevel);      // +0xB0
	switch (ConditionType) {
	case 0:
	case 1:
	case 4:
	case 7:
		crc(Conditions[0]); // +0xE4
		crc(Conditions[1]); // +0xE8
		break;
	default:
		break;
	}
	crc(Weight_Current); // +0xB8
	crc(Weight_Minimum); // +0xC0
	crc(Weight_Maximum); // +0xC8
	crc(IsForSkirmish);  // +0xD0
	crc(Enabled_Easy);   // +0xD2
	crc(Enabled_Normal); // +0xD3
	crc(Enabled_Hard);   // +0xD4
	crc(SideIndex);      // +0xAC
	crc(IsForBaseDefense); // +0xD1
}

// gamemd 0x41E480 AITriggerTypeClass::~AITriggerTypeClass()
// gamemd 0x41FFF0 AITriggerTypeClass::~AITriggerTypeClass() (deleting)
AITriggerTypeClass::~AITriggerTypeClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	AITriggerTypeClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0xA8B200
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractTypeClass's destructor (0x4109C0) follows.
}

// gamemd 0x41FCA0 AITriggerTypeClass::FindOrAllocate(char const *)
AITriggerTypeClass * AITriggerTypeClass::FindOrAllocate(char const * id)
{
	if (Game_stricmp("<none>", id) == 0 || Game_stricmp("none", id) == 0) { // 0x817474, 0x817694
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return Array.Items[i];
		}
	}
	// Out of memory answers null in the original; new throws here.
	return new AITriggerTypeClass(id); // 0x110 bytes; 0x41E350
}

// gamemd 0x41F580 AITriggerTypeClass::LoadFromINI(CCINIClass *)
bool AITriggerTypeClass::LoadFromINI(INIClass * ini)
{
	char line[0x200];
	ini->Reset(); // 0x526B00
	if (ini->ReadString("AITriggerTypes", ID, "", line, sizeof(line)) == 0) { // 0x8180F8; 0x528A10
		return false;
	}
	char const * token = std::strtok(line, ","); // 0x7C9CC2; 0x817F70
	if (token == nullptr) {
		return false;
	}
	// The name: strncpy of 0x30 characters, the 49th byte cleared, copied
	// whole into Name (+0x64).
	char name[0x31];
	std::strncpy(name, token, 0x30);
	name[0x30] = '\0';
	std::memcpy(Name, name, sizeof(name));

	token = std::strtok(nullptr, ",");
	if (token == nullptr) {
		return false;
	}
	Team1 = Team_Field(token); // +0xDC

	token = std::strtok(nullptr, ",");
	if (token == nullptr) {
		return false;
	}
	char field[0x18];
	Name_Field(field, token);
	OwnerHouseType = 0;  // +0xA0
	HouseIndex = -1;     // +0xA8
	if (Game_stricmp(field, "<all>") == 0) { // 0x81811C
		OwnerHouseType = 2;
	} else if (Game_stricmp(field, "<none>") != 0) {
		HouseIndex = HouseTypeClass::FindIndexOfName(field); // 0x5117D0
		if (HouseIndex != -1) {
			OwnerHouseType = 1;
		}
	}

	// The line's tech level is not read: the field must be there, and the
	// level is worked out from the teams below.
	if (std::strtok(nullptr, ",") == nullptr) {
		return false;
	}
	TechLevel = 0; // +0xB0

	token = std::strtok(nullptr, ",");
	if (token == nullptr) {
		return false;
	}
	ConditionType = std::atoi(token); // 0x7C9BFD; +0x98

	token = std::strtok(nullptr, ",");
	if (token == nullptr) {
		return false;
	}
	// The condition object: an infantry, vehicle, aircraft or building
	// type of that name, in that order.
	Name_Field(field, token);
	TechnoTypeClass * object = nullptr;
	int index = InfantryTypeClass::FindIndex(field); // 0x523C90
	if (index != -1) {
		object = InfantryTypeClass::Array.Items[index]; // 0xA8E34C
	} else if ((index = UnitTypeClass::FindIndex(field)) != -1) { // 0x747370
		object = UnitTypeClass::Array.Items[index]; // 0xA83CE4
	} else if ((index = AircraftTypeClass::FindIndex(field)) != -1) { // 0x41CAA0
		object = AircraftTypeClass::Array.Items[index]; // 0xA8B21C
	} else if ((index = BuildingTypeClass::FindIndex(field)) != -1) { // 0x45E7B0
		object = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	}
	ConditionObject = object; // +0xD8

	token = std::strtok(nullptr, ",");
	if (token == nullptr) {
		return false;
	}
	// The comparators: up to 32 bytes as pairs of hex digits (strtoul,
	// base 16, of a copy of the pair after "00" at 0x818170), whitespace
	// before each pair skipped; a lone last digit is a byte of its own.
	// Whitespace at the end of the field makes the original read the
	// byte after the terminator as the pair's second digit and walk on
	// into the next field; here an empty pair (a byte of 0) ends the walk.
	char const * text = token;
	unsigned count = 0;
	while (*text != '\0') {
		while (Is_Space(*text)) {
			++text;
		}
		char pair[3] = {text[0], '\0', '\0'};
		bool const atEnd = text[0] == '\0';
		if (!atEnd && text[1] != '\0') {
			pair[1] = text[1];
			text += 2;
		} else if (!atEnd) {
			text += 1;
		}
		if (count > 0x1F) {
			break;
		}
		Set_Condition_Byte(Conditions, count, static_cast<unsigned char>(std::strtoul(pair, nullptr, 16))); // 0x7C9DBD; +0xE4
		++count;
		if (atEnd) {
			break;
		}
	}

	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Weight_Current = Weight_Field(token); // +0xB8
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Weight_Minimum = Weight_Field(token); // +0xC0
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Weight_Maximum = Weight_Field(token); // +0xC8
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		IsForSkirmish = std::atoi(token) != 0; // +0xD0
	}
	std::strtok(nullptr, ","); // a field nothing reads
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		SideIndex = std::atoi(token); // +0xAC
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		IsForBaseDefense = std::atoi(token) != 0; // +0xD1
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Team2 = Team_Field(token); // +0xE0
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Enabled_Easy = std::atoi(token) != 0; // +0xD2
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Enabled_Normal = std::atoi(token) != 0; // +0xD3
	}
	if ((token = std::strtok(nullptr, ",")) != nullptr) {
		Enabled_Hard = std::atoi(token) != 0; // +0xD4
	}
	// The tech level: the highest of the two teams' task forces.
	if (Team1 != nullptr) {
		TechLevel = Team_Tech_Level(Team1, TechLevel);
	}
	if (Team2 != nullptr) {
		TechLevel = Team_Tech_Level(Team2, TechLevel);
	}
	return true;
}

// gamemd 0x41FB10 AITriggerTypeClass::SaveToINI(CCINIClass *)
bool AITriggerTypeClass::SaveToINI(INIClass * ini)
{
	char const * const none = "<none>"; // through the pointer at 0x818114
	char const * const team1 = Team1 != nullptr ? Team1->ID : none;
	char const * const team2 = Team2 != nullptr ? Team2->ID : none;
	char const * house = none;
	if (OwnerHouseType == 1) {
		if (HouseIndex != -1) {
			house = HouseTypeClass::ArrayItems[HouseIndex]->ID; // 0xA83C9C, unchecked
		}
	} else if (OwnerHouseType == 2) {
		house = "<all>"; // through the pointer at 0x818118
	}
	char const * const object = ConditionObject != nullptr ? ConditionObject->ID : none;
	// The 32 comparator bytes as hex pairs ("%02x", 0x8181B0).
	char hex[0x41];
	for (unsigned i = 0; i < 0x20; ++i) {
		std::sprintf(hex + 2 * i, "%02x", Condition_Byte(Conditions, i));
	}
	hex[0x40] = '\0';
	char line[0x200];
	// The executable's sprintf runs past the line for weights printed
	// longer than the buffer allows.
	FPU::Nearest const nearest; // the C runtime's float printing
	if constexpr (Fixes::Enabled) {
		// FIX AITriggerSaveLineBound: the executable sprintf's the line
		// unbounded into its 512-byte stack buffer (huge weights print
		// past it); this cuts the line at the buffer's end.
		std::snprintf(line, sizeof(line), "%s,%s,%s,%d,%d,%s,%s,%lf,%lf,%lf,%d,%d,%d,%d,%s,%d,%d,%d", // 0x818174
			Name, team1, house, TechLevel, ConditionType, object, hex,
			Weight_Current, Weight_Minimum, Weight_Maximum,
			IsForSkirmish ? 1 : 0, 0, SideIndex, IsForBaseDefense ? 1 : 0, team2,
			Enabled_Easy ? 1 : 0, Enabled_Normal ? 1 : 0, Enabled_Hard ? 1 : 0);
	} else {
		std::sprintf(line, "%s,%s,%s,%d,%d,%s,%s,%lf,%lf,%lf,%d,%d,%d,%d,%s,%d,%d,%d", // 0x7C8EF4, 0x818174
			Name, team1, house, TechLevel, ConditionType, object, hex,
			Weight_Current, Weight_Minimum, Weight_Maximum,
			IsForSkirmish ? 1 : 0, 0, SideIndex, IsForBaseDefense ? 1 : 0, team2,
			Enabled_Easy ? 1 : 0, Enabled_Normal ? 1 : 0, Enabled_Hard ? 1 : 0);
	}
	return ini->WriteString("AITriggerTypes", ID, line); // 0x528660
}

// gamemd 0x41EC90 AITriggerTypeClass::CivilianHouseOwns(HouseClass*, HouseClass*)
bool AITriggerTypeClass::CivilianHouseOwns(HouseClass *, HouseClass *) const
{
	// The side's index is looked up again on every pass.
	HouseClass * civilian = nullptr;
	int i = 0;
	for (;; ++i) {
		if (i >= HouseClass::ArrayCount) { // 0xA80238
			return false;
		}
		int const side = SideClass::FindIndex("Civilian"); // 0x6A46D0; 0x818164
		if (HouseClass::ArrayItems[i]->Type->SideIndex == side) { // 0xA8022C; +0x34, +0xBC
			civilian = HouseClass::ArrayItems[i];
			break;
		}
	}
	if (civilian == nullptr) {
		return false;
	}
	return Compare(Active_Count(civilian, ConditionObject), Conditions[0], Conditions[1]);
}

// gamemd 0x41FEE0 AITriggerTypeClass::TeamTypeCanReach(TeamTypeClass *, HouseClass *, HouseClass *) const (?)
bool AITriggerTypeClass::TeamTypeCanReach(TeamTypeClass * type, HouseClass * owner, HouseClass * enemy) const
{
	if (!type->field_F0 || enemy == nullptr) { // +0xF0
		return true;
	}
	CellStruct ownerCenter;
	CellStruct enemyCenter;
	owner->GetBaseCenter(&ownerCenter); // 0x50DEF0
	enemy->GetBaseCenter(&enemyCenter);
	MovementZone const zone = static_cast<MovementZone>(type->field_EC); // +0xEC
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const enemyZone = map.GetMovementZoneType(enemyCenter, zone, false); // 0x56D230
	int const ownerZone = map.GetMovementZoneType(ownerCenter, zone, false);
	if (!type->field_F1) { // +0xF1
		return ownerZone == enemyZone;
	}
	if (ownerZone == enemyZone) {
		return false;
	}
	return map.GetMovementZoneType(enemyCenter, static_cast<MovementZone>(5), false)
		== map.GetMovementZoneType(ownerCenter, static_cast<MovementZone>(5), false);
}

// gamemd 0x41E720 AITriggerTypeClass::ConditionMet(HouseClass*, HouseClass*, bool)
bool AITriggerTypeClass::ConditionMet(HouseClass * owner, HouseClass * enemy, bool enoughBaseDefense) const
{
	bool const baseDefense = (Team1 != nullptr && Team1->IsBaseDefense) // +0xDC; +0xF6
		|| (Team2 != nullptr && Team2->IsBaseDefense);                   // +0xE0
	if (Team1 == nullptr) {
		return false;
	}
	// Without an enemy, or below the minimum of base-defense teams, only
	// base-defense triggers; base-defense triggers only while the defense
	// is not enough.
	if (enemy == nullptr || Min_Defense_Rule_Applies(RulesClass::Instance, owner)) {
		if (!baseDefense || enoughBaseDefense) {
			return false;
		}
	} else if (baseDefense && enoughBaseDefense) {
		return false;
	}
	if (IsGlobal == 1 && Ignores_Global_AI_Triggers(ScenarioClass::Instance)) {
		return false;
	}
	if (!IsEnabled) { // +0xA4
		return false;
	}
	// The difficulty: the scenario's in a campaign (0 easy, 1 normal,
	// 2 hard); a skirmish trigger by the owner's AIDifficulty (0 hard,
	// 1 normal, 2 easy) otherwise. Another value passes.
	int level = -1;
	if (SessionClass::Instance.GameMode == 0) {
		level = ScenarioClass::Instance->Difficulty1; // +0x60C
	} else {
		if (!IsForSkirmish) {
			return false;
		}
		int const difficulty = owner->AIDifficulty; // +0x184
		level = difficulty == 0 ? 2 : difficulty == 1 ? 1 : difficulty == 2 ? 0 : -1;
	}
	if ((level == 0 && !Enabled_Easy) || (level == 1 && !Enabled_Normal) || (level == 2 && !Enabled_Hard)) {
		return false;
	}
	// The house: none never; one country must be the owner's (by its
	// type's ArrayIndex, +0xB8); "<all>" and any other kind pass.
	if (OwnerHouseType == 0) {
		return false;
	}
	if (OwnerHouseType == 1 && owner->Type->ArrayIndex != HouseIndex) {
		return false;
	}
	// The side: 1, 2, 3 for sides 0, 1, 2; anything else passes.
	if ((SideIndex == 1 && owner->SideIndex != 0) || (SideIndex == 2 && owner->SideIndex != 1) // +0x1E8
		|| (SideIndex == 3 && owner->SideIndex != 2)) {
		return false;
	}
	if (owner->TechLevel < TechLevel) { // +0x1D4
		return false;
	}
	bool met = false;
	if (enemy == nullptr) {
		met = ConditionType == 1 ? OwnerHouseOwns(owner, nullptr) : ConditionType == -1;
	} else {
		switch (ConditionType) {
		case -1:
			met = true;
			break;
		case 0:
			met = EnemyHouseOwns(owner, enemy);
			break;
		case 1:
			met = OwnerHouseOwns(owner, enemy);
			break;
		case 2:
		case 3: {
			// The enemy's IHouse: Power_Drain (slot 9) first, then
			// Power_Output (slot 8); the surplus is compared as a double
			// against 100.0 (0x7E2AC0) or 0.0 (0x7E2800).
			long const drain = enemy->Power_Drain();   // 0x4F6A10
			long const output = enemy->Power_Output(); // 0x4F6A00
			int const surplus = static_cast<int>(static_cast<unsigned>(output) - static_cast<unsigned>(drain));
			met = Below(surplus, ConditionType == 2 ? 100.0 : 0.0);
			break;
		}
		case 4:
			met = HouseCredits(owner, enemy);
			break;
		case 5:
			met = IronCurtainCharged(owner, enemy);
			break;
		case 6:
			met = ChronoSphereCharged(owner, enemy);
			break;
		case 7:
			met = CivilianHouseOwns(owner, enemy);
			break;
		default:
			return false;
		}
	}
	if (!met) {
		return false;
	}
	if (!TeamTypeCanReach(Team1, owner, enemy)) {
		return false;
	}
	if (Team2 != nullptr && !TeamTypeCanReach(Team2, owner, enemy)) {
		return false;
	}
	if (!owner->CanFillTaskForce(Team1)) { // 0x509610
		return false;
	}
	if (Team2 != nullptr && !owner->CanFillTaskForce(Team2)) {
		return false;
	}
	// A type with a Max of 0 or more makes no team beyond it.
	if (Team1->Max >= 0 && Team1->Max <= owner->CountTeamsOfType(Team1)) { // +0xB8; 0x5095D0
		return false;
	}
	if (Team2 != nullptr && Team2->Max >= 0 && Team2->Max <= owner->CountTeamsOfType(Team2)) {
		return false;
	}
	return true;
}

void AITriggerTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ConditionType));
	Put32(image, 0x9C, static_cast<unsigned>(IsGlobal));
	Put32(image, 0xA0, static_cast<unsigned>(OwnerHouseType));
	image[0xA4] = IsEnabled ? 1 : 0;
	Put32(image, 0xA8, static_cast<unsigned>(HouseIndex));
	Put32(image, 0xAC, static_cast<unsigned>(SideIndex));
	Put32(image, 0xB0, static_cast<unsigned>(TechLevel));
	std::memcpy(image + 0xB8, &Weight_Current, 8);
	std::memcpy(image + 0xC0, &Weight_Minimum, 8);
	std::memcpy(image + 0xC8, &Weight_Maximum, 8);
	image[0xD0] = IsForSkirmish ? 1 : 0;
	image[0xD1] = IsForBaseDefense ? 1 : 0;
	image[0xD2] = Enabled_Easy ? 1 : 0;
	image[0xD3] = Enabled_Normal ? 1 : 0;
	image[0xD4] = Enabled_Hard ? 1 : 0;
	Put32(image, 0xD8, IdOf(ConditionObject));
	Put32(image, 0xDC, IdOf(Team1));
	Put32(image, 0xE0, IdOf(Team2));
	for (int i = 0; i < 8; ++i) {
		Put32(image, 0xE4 + 4 * i, static_cast<unsigned>(Conditions[i]));
	}
	Put32(image, 0x104, static_cast<unsigned>(TimesExecuted));
	Put32(image, 0x108, static_cast<unsigned>(TimesCompleted));
}

void AITriggerTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ConditionType = static_cast<int>(Get32(image, 0x98));
	IsGlobal = static_cast<int>(Get32(image, 0x9C));
	OwnerHouseType = static_cast<int>(Get32(image, 0xA0));
	IsEnabled = image[0xA4] != 0;
	HouseIndex = static_cast<int>(Get32(image, 0xA8));
	SideIndex = static_cast<int>(Get32(image, 0xAC));
	TechLevel = static_cast<int>(Get32(image, 0xB0));
	std::memcpy(&Weight_Current, image + 0xB8, 8);
	std::memcpy(&Weight_Minimum, image + 0xC0, 8);
	std::memcpy(&Weight_Maximum, image + 0xC8, 8);
	IsForSkirmish = image[0xD0] != 0;
	IsForBaseDefense = image[0xD1] != 0;
	Enabled_Easy = image[0xD2] != 0;
	Enabled_Normal = image[0xD3] != 0;
	Enabled_Hard = image[0xD4] != 0;
	ConditionObject = FromId<TechnoTypeClass>(Get32(image, 0xD8));
	Team1 = FromId<TeamTypeClass>(Get32(image, 0xDC));
	Team2 = FromId<TeamTypeClass>(Get32(image, 0xE0));
	for (int i = 0; i < 8; ++i) {
		Conditions[i] = static_cast<int>(Get32(image, 0xE4 + 4 * i));
	}
	TimesExecuted = static_cast<int>(Get32(image, 0x104));
	TimesCompleted = static_cast<int>(Get32(image, 0x108));
}
