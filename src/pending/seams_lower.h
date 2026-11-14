#pragma once

// Not game functions: the forwarding seams of the lower range (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "mission/missioncontrolclass.h"
#include "runtime/structures.h"

class AbstractClass;
class AirstrikeClass;
class BuildingClass;
class CellClass;
template<class T> class DynamicVectorClass;
class FootClass;
class HouseClass;
class ObjectClass;
class SidebarClass;
class TechnoClass;

namespace Seam {

// (No seam is open here: 0x65E850 is Reinforcements::Create_Air_Reinforcement
// since wave 15a.)

} // namespace Seam
