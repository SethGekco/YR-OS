#pragma once

// Not game functions: the dialog pass's forwarding seams (wave 23a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and was not converted yet
// was reached through a free function here: Seam::Class_Method(self,
// args...) whose whole body was Pending::Call<R>(0xADDRESS, self, args...).
// The call aborted unless a test had installed a handler of that exact
// signature. When the owner converted the function, the forwarder's callers
// called the real member and the forwarder went.
//
// Wave 24d: the two forwarders of wave 23a (WOL::Request_Accept 0x7A2730
// and WOL::Rows_In_Use 0x7A2800, converted in wave 23b) are gone; their
// callers (NetShare::Ask_For_Accept, NetShare::Accept_Map_Choice) call
// them. No forwarder is open.

namespace Seam {
} // namespace Seam
