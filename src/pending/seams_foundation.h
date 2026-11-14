#pragma once

// Not game functions: the forwarding seams of the foundation pass (wave 13a;
// AGENTS.md, runtime/pending.h).
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "runtime/structures.h"

namespace Seam {

// (0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &,
// TechnoClass *, WaveType, AbstractClass *) was a seam here; converted in
// wave 13b, its caller TechnoClass::Fire (0x6FDD50) makes the wave with
// GameNew.)

} // namespace Seam
