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

#include "runtime/structures.h"

class HouseClass;
class UnitClass;

namespace Seam {

// (?) HouseClass's nearest enemy vehicle around `coords` (0x500300, 471
// bytes; the house in ECX; handler signature
// UnitClass *(HouseClass *, CoordStruct const *)): among the 369 cells of
// the spiral table at 0xABD490 around the cell of `coords`, the vehicle
// (CellClass::GetUnit) out of limbo, without an owner or owned by a house
// not allied with this one, outside this house's zones (WhichZone -1),
// above -21 leptons and not cloaked, nearest to `coords`; null for none.
// AircraftClass::Mission_Guard (0x41A5C0) calls it for a computer
// player's aircraft.
UnitClass * HouseClass_Nearest_Enemy_Unit(HouseClass * self, CoordStruct const & coords);

} // namespace Seam
