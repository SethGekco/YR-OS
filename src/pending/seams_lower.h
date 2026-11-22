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

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a, Audio::Service calls it directly.)

// (0x500300 HouseClass::Nearest_Enemy_Unit had a forwarder here; converted
// in wave 21a, AircraftClass::Mission_Guard calls it directly.)

// (0x623CD0, the "insert the disc" dialog, had a forwarder here; converted
// in wave 22a as UI::InsertCDDialog, CD::InsertCDDialog calls it.)

// (0x6B0DB0, the slave manager moving on, had a forwarder here; converted
// in wave 22a as SlaveManagerClass::Relocate, BuildingClass::
// Mission_Selling calls it.)

#include "core/basicstructures.h"

namespace Seam {

} // namespace Seam
