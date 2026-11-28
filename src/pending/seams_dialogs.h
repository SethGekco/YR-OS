#pragma once

// Not game functions: the dialog pass's forwarding seams (wave 23a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.
//
// Wave 24d: the two forwarders of wave 23a (WOL::Request_Accept 0x7A2730
// and WOL::Rows_In_Use 0x7A2800, converted in wave 23b) are gone; their
// callers (NetShare::Ask_For_Accept, NetShare::Accept_Map_Choice) call
// them. No forwarder is open.

namespace Seam {
} // namespace Seam
