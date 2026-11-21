#pragma once

#include "core/basicstructures.h"

// Not game functions: the forwarding seams of the Westwood Online pass
// (wave 21w; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...)
// whose whole body is Pending::Call<R>(0xADDRESS, args...): the call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder becomes the real call.
class Wstring;
class WideWstring;

namespace Seam {

// (?) The network brought up again for the internet game (0x52F3F0, 539
// bytes, "About to initialise the network connection"): the interface
// remade (WinsockInterfaceClass), the timing set. WOL::Start_Game_Now
// calls it when the start fails. Named by behavior.
bool Init_Network();

// (?) NetShare's message box (0x5E2CD0, 364 bytes, a __fastcall: `text`
// in ECX, `kind` in EDX): the template opened with `text` in its control
// 0x5B0 and run modally (0x7759E0) with `service` called while it waits;
// its answer. WOL::Start_Game_Now calls it with kind 0 and the online
// pump's thunk (0x77D710). Named by behavior.
int NetShare_Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag);

// (?) The lobby's pregame setup (0x5E7460, 126 bytes, "Pregame setup for
// %d players"). WOL::Start_Game_Now calls it last. Named by behavior.
void NetShare_Pregame_Setup();

// (?) The host's map preview downloaded (0x5E7920, 707 bytes).
// WOL::Check_Preview_Mode calls it. Named by behavior.
void NetShare_Download_Preview();

// (?) The OwnerDraw dialog entry of `window` marked (its FlagD8, +0xD8,
// set; 0x608440, 92 bytes, a __fastcall). The verification dialog's
// procedure calls it. Named by behavior.
void OwnerDraw_Mark_Dialog(void * window);

// (?) A narrow string made from the wide text of `wide` packed into 7-bit
// characters (0x7B82E0, 251 bytes, a __fastcall: the result object in
// ECX, `wide` in EDX; the packing is 0x4335E0's, into (length + 1) * 16
// / 7 bytes). WOL::Options_Text sends the map's description through it.
// Named by behavior.
Wstring Wstring_From_Wide_Packed(WideWstring const * wide);

} // namespace Seam
