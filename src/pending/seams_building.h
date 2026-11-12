#pragma once

// Not game functions: the forwarding seams of the BuildingClass work
// (AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class's owner and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

namespace Seam {

// The byte at 0x880CF4 (the Map object +0x150C), which BuildingClass::Unlimbo
// sets before it asks for the sidebar's redraw. MERGE: belongs to the map
// layer that owns it once that declares it.
extern bool MapByte_880CF4; // 0x880CF4

} // namespace Seam
