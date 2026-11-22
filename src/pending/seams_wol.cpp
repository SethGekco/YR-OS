// The Westwood Online pass's forwarding seams (pending/seams_wol.h).

#include "pending/seams_wol.h"

#include "lobby/lobby.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"

// Converted by the wave 22a lobby pass (NetShare::Message_Box); the
// forwarder stays for its callers.
int Seam::NetShare_Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag)
{
	return NetShare::Message_Box(text, kind, service, flag); // 0x5E2CD0
}

// Converted by the wave 22a lobby pass (NetShare::Download_Preview); the
// forwarder stays for WOL::Check_Preview_Mode.
void Seam::NetShare_Download_Preview()
{
	NetShare::Download_Preview(); // 0x5E7920
}

// Converted by the wave 22a foundation (Wstring::PackedFromWide); the
// forwarder stays for its callers (WOL::Options_Text and
// NetShare::LAN_Options_Text).
Wstring Seam::Wstring_From_Wide_Packed(WideWstring const * wide)
{
	return Wstring::PackedFromWide(*wide); // 0x7B82E0
}

// pending 0x7B7740 FUN_007B7740()
WideWstring Seam::WideWstring_Lower_Copy(WideWstring const * text)
{
	return Pending::Call<WideWstring>(0x7B7740, text);
}

// pending 0x69BD60 FUN_0069BD60()
void Seam::SessionClass_Allocate_Ports(SessionClass * self)
{
	Pending::Call<void>(0x69BD60, self);
}
