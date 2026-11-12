#pragma once

// Not game functions: the forwarding seams of the team, script, task force,
// AI trigger and trigger type classes (AGENTS.md, runtime/pending.h,
// docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class and is not converted yet is
// reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.
//
// A function without a known name is named by its address (sub_XXXXXX),
// with the class of the object it is called on in front.

#include "core/basicstructures.h"

class AbstractTypeClass;
class FootClass;
class HouseClass;
class INIClass;
class TeamTypeClass;

namespace Seam {

// --- the type classes' loading path -------------------------------------

// 0x410960 AbstractTypeClass::AbstractTypeClass(noinit_t): the no-init
// constructor every type's Load runs in place after Internal_Load; it
// resolves UIName from UINameLabel again (StringTable::LoadString, or the
// empty string 0x887734 without a label). Called by the Load slots of
// AITriggerTypeClass (0x41E540), ScriptTypeClass (0x691D90),
// TaskForceClass (0x6E86A0), TeamTypeClass (0x6F1BB0), TagTypeClass
// (0x6E6410) and TriggerTypeClass (0x727BF0).
void AbstractTypeClass_NoInit(AbstractTypeClass * self);

// --- type lookups by name ------------------------------------------------

// 0x523C90, a __fastcall with the name in ECX: the index of the infantry
// type named `name` (case does not matter), -1 for none or for "<none>"
// and "none". Called by TaskForceEntryStruct::FromString (0x4C4EF0) and
// AITriggerTypeClass::LoadFromINI (0x41F580).
int InfantryTypeClass_FindIndex(char const * name);

// 0x41CAA0, a __fastcall with the name in ECX: the index of the aircraft
// type named `name`, -1 for none or a null name. Called by
// TaskForceEntryStruct::FromString and AITriggerTypeClass::LoadFromINI.
int AircraftTypeClass_FindIndex(char const * name);

// --- the INI's house entries ---------------------------------------------

// 0x475540 INIClass::ReadHouseType(const char*, const char*, int): the
// house (country index, or a multiplayer slot) a key names; `defaultValue`
// without the key. Called by TeamTypeClass::LoadFromINI (0x6F1090).
int INIClass_ReadHouseType(INIClass * self, char const * section, char const * key, int defaultValue);

// 0x475610 (?) INIClass::WriteHouseType(const char*, const char*, int):
// the house's name (or "<none>", "<random>", a slot name) under the key.
// Called by TeamTypeClass::SaveToINI (0x6F1550).
void INIClass_WriteHouseType(INIClass * self, char const * section, char const * key, int value);

// --- the house -----------------------------------------------------------

// 0x4F6A00 / 0x4F6A10, slots 8 and 9 of the IHouse interface at +0x24 of
// the house: IHouse::Power_Output and IHouse::Power_Drain. Called by
// AITriggerTypeClass::ConditionMet (0x41E720), conditions 2 and 3.
long HouseClass_Power_Output(HouseClass * self);
long HouseClass_Power_Drain(HouseClass * self);

// 0x509610 (?) HouseClass::CanFillTaskForce(TeamTypeClass *): whether the
// house can field every entry of the type's task force (a buildable type,
// or outside a campaign a recruitable foot of its own). Called by
// AITriggerTypeClass::ConditionMet (0x41E720).
bool HouseClass_sub_509610(HouseClass * self, TeamTypeClass * type);

// --- the foot ------------------------------------------------------------

// 0x4E0080: whether the foot is ordered into a bio reactor, a battle
// bunker or a neutral building (+0x68F, +0x690, +0x691). Called by
// TeamClass::CanAddMember (0x6EA610).
bool FootClass_sub_4E0080(FootClass * self);

// 0x4DA020, a __thiscall with two pointers: copies the cell at `in` to
// `out` and answers `out` (the foot is not read). Called by
// TeamClass::Regroup (0x6EB870).
CellStruct * FootClass_sub_4DA020(FootClass * self, CellStruct * out, CellStruct const * in);

} // namespace Seam
