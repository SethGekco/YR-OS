// The Westwood Online pass's forwarding seams (pending/seams_wol.h).

#include "pending/seams_wol.h"

#include "game/init.h"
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

// Converted by the wave 23a foundation (Game::Machine_Rating); the
// forwarder stays for WOL::Request_Match.
int Seam::Machine_Rating()
{
	return Game::Machine_Rating(); // 0x5355D0
}

// pending 0x595FB0 Generate_Random_Map(HWND, bool (*)()) (?)
void Seam::Generate_Random_Map(void * dialog, bool (*service)())
{
	Pending::Call<void>(0x595FB0, dialog, service);
}

// pending 0x791B10 Guest_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Guest_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x791B10, dialog, message, wParam, lParam);
}

// pending 0x551630 View_Html_External(char const *) (?)
bool Seam::View_Html_External(char const * url)
{
	return Pending::Call<bool>(0x551630, url);
}

// pending 0x78DB70 Create_Game_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Create_Game_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x78DB70, dialog, message, wParam, lParam);
}

// pending 0x78F7F0 Host_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Host_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x78F7F0, dialog, message, wParam, lParam);
}

// pending 0x7853FA New_Chat_Event_Sink() (?)
void * Seam::New_Chat_Event_Sink()
{
	return Pending::Call<void *>(0x7853FA);
}

// pending 0x7854D8 New_NetUtil_Event_Sink() (?)
void * Seam::New_NetUtil_Event_Sink()
{
	return Pending::Call<void *>(0x7854D8);
}

