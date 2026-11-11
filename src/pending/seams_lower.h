#pragma once

// Not game functions: the lower range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

class ObjectClass;

namespace Seam {

// 0x5F4160, ObjectClass slot 59 (+0xEC; YRpp: DropAsBomb), the one body
// every vtable holds for the slot. Called by CellClass::BlowUpBridge for
// what stood on the bridge.
void ObjectClass_DropAsBomb(ObjectClass * self);

} // namespace Seam
