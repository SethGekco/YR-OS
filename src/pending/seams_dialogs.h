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

namespace Seam {

// (?) 0x7A2730: online, the host's request for acceptance (WOL::Chat's
// RequestPublicGameOptions with "G" when there is a chat object). Converted
// in wave 23b (WOL::Request_Accept, wol/setupprocs.h): a plain call now.
// Caller: NetShare::Ask_For_Accept (0x5E3630).
void WOL_Request_Accept();

// (?) 0x7A2800: online, NetShare::RowsInUse on the WOL lobby dialog (0xC2,
// UI::FindDialog): `start` in ECX, `ignoreComputers` in EDX,
// `ignoreObservers` on the stack (LobbyRowsInUse is the LAN's). Converted
// in wave 23b (WOL::Rows_In_Use, wol/setupprocs.h): a plain call now.
// Caller: NetShare::Accept_Map_Choice (0x5E7160).
bool WOL_Rows_In_Use(int start, bool ignoreComputers, bool ignoreObservers);

} // namespace Seam
