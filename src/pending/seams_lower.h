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

// 0x65E850 (?) a free __fastcall (house in ECX, type index in EDX, seven
// stack arguments, `ret 0x1C`): `count` aircraft of
// AircraftTypeClass::Array[aircraftType] are made for `house` with
// `mission`, `target` and `destination`, carrying `passengerCount`
// infantry of type `passengerType`, each one marked with and threaded
// into `airstrike` (FootClass::NextTeamMember from its FirstObject);
// answers the number made. Named by behavior after the reinforcement code
// around it. Called by AirstrikeClass::Launch (0x41D860).
int Create_Air_Reinforcement(HouseClass * house, int aircraftType, int count, Mission mission,
	AbstractClass * target, AbstractClass * destination, int passengerType, int passengerCount,
	AirstrikeClass * airstrike);

} // namespace Seam
