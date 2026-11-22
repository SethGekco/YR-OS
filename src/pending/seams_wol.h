#pragma once

#include "core/basicstructures.h"

// Not game functions: the forwarding seams of the Westwood Online pass
// (wave 21w; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...)
// whose whole body is Pending::Call<R>(0xADDRESS, args...): the call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder becomes the real call.
class SessionClass;
class Wstring;
class WideWstring;

namespace Seam {

// (?) NetShare's message box (0x5E2CD0, 364 bytes, a __fastcall: `text`
// in ECX, `kind` in EDX): the template opened with `text` in its control
// 0x5B0 and run modally (0x7759E0) with `service` called while it waits;
// its answer. WOL::Start_Game_Now calls it with kind 0 and the online
// pump's thunk (0x77D710). Not a seam any more: the wave 22a lobby pass
// converted it (NetShare::Message_Box, lobby/lobby.h), which this
// forwards to. Named by behavior.
int NetShare_Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag);

// (?) The host's map preview downloaded (0x5E7920, 707 bytes).
// WOL::Check_Preview_Mode calls it. Not a seam any more: the wave 22a
// lobby pass converted it (NetShare::Download_Preview), which this
// forwards to. Named by behavior.
void NetShare_Download_Preview();


// (?) A narrow string made from the wide text of `wide` packed into 7-bit
// characters (0x7B82E0, a __fastcall: the result object in ECX, `wide`
// in EDX; the packing is 0x4335E0's, into (length + 1) * 16 / 7 bytes).
// WOL::Options_Text and NetShare::LAN_Options_Text send the map's
// description through it. Not a seam any more: the wave 22a foundation
// converted it (Wstring::PackedFromWide), which this forwards to. Named by
// behavior.
Wstring Wstring_From_Wide_Packed(WideWstring const * wide);

// (?) A lower-cased copy of `text` (0x7B7740, 158 bytes, a __thiscall on
// `text` with the result object on the stack): the wide buffer copied,
// A to Z lowered (towlower 0x7CAFF4), then copied again into the result
// (null for a null buffer). WOL::Node_Mark (0x77EBA0) lowers the game's
// name with it. Named by behavior.
WideWstring WideWstring_Lower_Copy(WideWstring const * text);

// (?) The session's ports allocated and the connection pairs located
// (0x69BD60, 1,845 bytes, "Allocating port numbers and locating ...").
// WOL::Verify_Connection_Paths (0x7947B0) calls it. Named by behavior.
void SessionClass_Allocate_Ports(SessionClass * self);

} // namespace Seam
