#pragma once

// Not game functions: the forwarding seams of the vehicle and locomotor pass
// (AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class BulletClass;
class TechnoClass;

namespace Seam {

// 0x6FDD50 TechnoClass::Fire(AbstractClass *, int) (slot 243, 7,167
// bytes): the shot itself; the bullet made, or null. Called by
// UnitClass::Fire.
BulletClass * TechnoClass_Fire(TechnoClass * self, AbstractClass * target, int weaponIndex);

} // namespace Seam
