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

class HouseClass;
class TeamTypeClass;

namespace Seam {

// --- the house -----------------------------------------------------------
//
// These three are converted (src/house/houseai.cpp); their caller,
// AITriggerTypeClass::ConditionMet (0x41E720), is in another range's file,
// so the forwarders stay and call the members.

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

} // namespace Seam
