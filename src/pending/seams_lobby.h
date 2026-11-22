#pragma once

// Not game functions: the lobby pass's forwarding seams (waves 21a and 22a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a"). Each
// is Seam::Class_Method(args...) whose whole body is Pending::Call<R>(
// 0xADDRESS, args...): the call aborts unless a test installed a handler
// of that exact signature. When the owner converts the function, the
// forwarder becomes the real call.
//
// Wave 21b closed the only one of wave 21a: the LAN lobby's game options as
// text 0x5DBB60, converted as NetShare::LAN_Options_Text (session/
// netshareoptions.cpp; NetShare::Send_Game_Options calls it directly).

class RefCountPtr;
class Wstring;

namespace Seam {

// ---- Wave 22a: the lobby dialog procedures' callees of other classes.

// (?) 0x77E900 (WOL, __fastcall: `name` ECX, `accepted` EDX): the lobby
// player named `name` (this player for an empty name) marked `accepted`
// and the lists refreshed. Caller: NetShare::Withdraw_Accept 0x5E3AB0.
// No longer a seam: WOL::Set_User_Accepted (wol/playerrows.h, wave 22w).
void WOL_Set_User_Accepted(Wstring const * name, int accepted);

// (?) 0x7B0390 (WOL, __fastcall: `result` ECX, `key` EDX): the ladder
// rules kept for `key` (the map at 0xB77F6C) put in `result` (an empty
// pointer for none); answers `result`. Caller: NetShare::Show_Game_Options
// 0x5E3010. No longer a seam: WOL::Ladder_Rules (wol/wdt.h, wave 22u).
RefCountPtr * WOL_Ladder_Rules(RefCountPtr * result, int key);

// ---- Wave 22a: the modem dialogs' callees of other classes.

} // namespace Seam

class WideWstring;

namespace Seam {

// ---- Wave 22a: the options decoder's callees of other classes.

// (?) 0x77ED00 (WOL, 644 bytes, a __fastcall: `name` in ECX, `country` in
// EDX, `color`, `start` and `team` on the stack): the internet lobby's
// row of the player named `name` given those options; answers whether
// anything changed. Caller: NetShare::Decode_Game_Options 0x5E3D10. No
// longer a seam: WOL::Apply_Player_Options (wol/playerrows.h, wave 22w).
bool WOL_Apply_Player_Options(Wstring const * name, int country, int color, int start, int team);

// (?) 0x7B83E0 (WideWstring, a __fastcall: the result object in ECX,
// `packed` in EDX): the wide text packed into 7-bit characters in
// `packed` unpacked (the inverse of Seam::Wstring_From_Wide_Packed,
// 0x7B82E0). Caller: NetShare::Decode_Game_Options 0x5E3D10 (the map's
// description). No longer a seam: WOL::Wide_From_Packed
// (wol/packedtext.h, wave 22w).
WideWstring WideWstring_From_Packed(Wstring const * packed);

} // namespace Seam
