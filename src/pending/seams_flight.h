#pragma once

// Not game functions: the forwarding seams of the flight pass (wave 13a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes; a forwarder still called from another range's file calls the real
// member until that file stops using it.

class AbstractClass;
class FootClass;
class TechnoClass;

namespace Seam {

// FootClass::IsLandZoneClear (slot 340, converted, wave 13b): forwards to
// the member. Called by FlyLocomotionClass::Process_Landing_Takeoff.
bool FootClass_IsLandZoneClear(FootClass * self, AbstractClass * destination);

// TechnoClass::Look_For_Target (converted, wave 13b): forwards to the
// member. Called by TeleportLocomotionClass::Warp_Timer_AI.
bool TechnoClass_Look_For_Target(TechnoClass * self);

} // namespace Seam
