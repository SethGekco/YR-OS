#pragma once

#include "core/basicstructures.h"

#include <cstdint>

// Not game functions: the forwarding seams of the Westwood Online pass
// (wave 21w; AGENTS.md, runtime/pending.h). Each is Seam::Name(args...)
// whose whole body is Pending::Call<R>(0xADDRESS, args...): the call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder becomes the real call.
class SessionClass;
class Wstring;
class WideWstring;

namespace Seam {

// (0x5E2CD0 NetShare's message box, 0x5E7920 NetShare's preview download,
// 0x5355D0 Machine_Rating, 0x595FB0 Generate_Random_Map and 0x551630
// View_Html_External were forwarders here; since wave 25b the WOL code
// calls NetShare::Message_Box and NetShare::Download_Preview (lobby/
// lobby.h), Game::Machine_Rating (game/init.h), ::Generate_Random_Map
// (mapseed/rmgdialog.h) and ::View_Html_External (ui/viewhtml.h).)

// (?) A narrow string made from the wide text of `wide` packed into 7-bit
// characters (0x7B82E0, a __fastcall: the result object in ECX, `wide`
// in EDX; the packing is 0x4335E0's, into (length + 1) * 16 / 7 bytes).
// NetShare::LAN_Options_Text sends the map's description through it
// (WOL::Options_Text calls Wstring::PackedFromWide since wave 25b). Not a
// seam any more: the wave 22a foundation converted it
// (Wstring::PackedFromWide), which this forwards to. Named by behavior.
Wstring Wstring_From_Wide_Packed(WideWstring const * wide);

// (0x791B10 Guest_Setup_Proc was a seam here; converted in wave 23b,
// WOL::Guest_Setup_Proc in wol/setupprocs.h, which OnChannelJoin calls.)

// (0x78DB70 Create_Game_Proc was a seam here; converted in wave 23b,
// WOL::Create_Game_Proc in wol/setupprocs.h, which Create_Game runs.)

// (0x78F7F0 Host_Setup_Proc was a seam here; converted in wave 25a,
// WOL::Host_Setup_Proc in wol/setupprocs.h, which WOL::Create_Game opens
// dialog 0xC2 with.)

// (0x6B9740 PCX::Load_Bitmap was a seam here; converted in wave 25a by
// the foundation pass, ui/pcxbitmap.cpp, which the chat sink's
// OnConnection calls for each game type's icon.)

// (0x79DB50 Page_Reply_Proc and 0x79E520 Buddy_List_Proc were seams here;
// converted in wave 25a: WOL::Page_Reply_Proc in wol/sinkpages.h, which
// the chat sink's OnPaged and OnPagedUnicode open dialog 0x11E with, and
// WOL::Buddy_List_Proc in wol/buddylistscreen.h, which Buddy_List_Screen
// begins dialog 0x116 with.)

} // namespace Seam
