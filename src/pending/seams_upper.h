#pragma once

// Not game functions: the upper range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

class InputManagerClass;

namespace Seam {

// 0x54F720 InputManagerClass::DoSomething(). Called by
// ScenarioClass::LockUserInput / UnlockUserInput / PauseFor / EndPause.
void InputManagerClass_DoSomething(InputManagerClass * self);

// The input manager (YRpp: InputManagerClass::Instance, a pointer at
// 0x87F770), handed to the seam above as it is. MERGE: belongs to the
// class once its owner declares it.
extern InputManagerClass * InputManagerInstance; // 0x87F770

} // namespace Seam
