#pragma once

// Not game functions: the lobby pass's forwarding seams (wave 21a; AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee outside the lobby's ranges that is not converted yet is reached
// through a free function here whose whole body is Pending::Call<R>(0xADDRESS,
// args...). The call aborts unless a test installed a handler of that exact
// signature. When the owner converts the function, the forwarder becomes the
// real call or goes.

namespace Seam {

// (?) The LAN lobby's game options written as text into `buffer` (0x208
// bytes, zeroed by the caller; 0x5DBB60, 689 bytes, `buffer` in ECX;
// handler signature void(char *)). NetShare::Send_Game_Options calls it
// outside WOL.
void NetShare_LAN_Options_Text(char * buffer);

} // namespace Seam
