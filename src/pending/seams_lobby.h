#pragma once

// Not game functions: the lobby pass's forwarding seams (wave 21a; AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a"). Each was
// Seam::Class_Method(args...) whose whole body was Pending::Call<R>(0xADDRESS,
// args...).
//
// Wave 21b closed the only one: the LAN lobby's game options as text
// 0x5DBB60, converted as NetShare::LAN_Options_Text (session/
// netshareoptions.cpp; NetShare::Send_Game_Options calls it directly). No
// forwarder is open here.

namespace Seam {
} // namespace Seam
