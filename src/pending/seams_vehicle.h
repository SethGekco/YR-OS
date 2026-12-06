#pragma once

// Not game functions: the vehicle pass's forwarding seams (wave 14a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class and was not converted yet was
// reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body was Pending::Call<R>(0xADDRESS, self, args...). The call
// aborted unless a test had installed a handler of that exact signature.
// When the owner converted the function, the forwarder's callers called the
// real member and the forwarder went.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class FootClass;
class TechnoClass;

namespace Seam {

// None open (wave 14b closed the last one, 0x710000 TechnoClass::
// ImbueLocomotor; BulletClass::Detonate calls it directly). The includes
// above stay: other files may include this header.

} // namespace Seam
