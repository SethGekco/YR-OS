#pragma once

// Not game functions: the vehicle pass's forwarding seams (wave 14a; AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class and is not converted yet is
// reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class FootClass;
class TechnoClass;

namespace Seam {

// None open (wave 14b closed the last one, 0x710000 TechnoClass::
// ImbueLocomotor; BulletClass::Detonate calls it directly). The includes
// above stay: other files may include this header.

} // namespace Seam
