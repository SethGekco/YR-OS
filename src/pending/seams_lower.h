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

#include "core/basicstructures.h"

class SlaveManagerClass;

namespace Seam {

// Wave 21b (lower range): the CD check's dialog.
// (?) The "insert the disc" dialog (0x623CD0, a free function of the
// dialog code taking `text` in ECX): a dialog opened (0x622650) with
// `text` sent to its control 0x5B0 (message 0x4B2), shown and brought to
// the front; the messages pumped until a button is pressed; closed
// (0x622720). True when the button pressed is OK (0x5C1). Caller:
// CD::InsertCDDialog (0x479110).
bool UI_InsertCDDialog(WideChar const * text);

// Wave 21b (lower range): the sale of a slave miner's base.
// (?) A slave manager whose owner moves on (0x6B0DB0, a SlaveManagerClass
// member taking no arguments): for an owner vehicle with a destination
// it either settles (state 0, Guard) when the ore field it is sent to is
// the one it stands at, or drives there (Move, state 2) and recalls the
// slaves; for an owner building with an ArchiveTarget it sets out for
// that ore (state 6); otherwise Guard and state 0. Named by behavior.
// Caller: BuildingClass::Mission_Selling (0x449C30), status 0, when the
// building's ArchiveTarget is an ore cell (not its own).
void SlaveManagerClass_Relocate(SlaveManagerClass * self);

} // namespace Seam
