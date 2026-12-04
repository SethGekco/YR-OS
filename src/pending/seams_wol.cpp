// The Westwood Online pass's forwarding seams (pending/seams_wol.h).

#include "pending/seams_wol.h"

#include "runtime/wstring.h"

// Converted by the wave 22a foundation (Wstring::PackedFromWide); the
// forwarder stays for NetShare::LAN_Options_Text (WOL::Options_Text calls
// Wstring::PackedFromWide since wave 25b).
Wstring Seam::Wstring_From_Wide_Packed(WideWstring const * wide)
{
	return Wstring::PackedFromWide(*wide); // 0x7B82E0
}
