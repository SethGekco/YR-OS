// The Westwood Online pass's forwarding seams (pending/seams_wol.h).

#include "pending/seams_wol.h"

#include "game/init.h"
#include "lobby/lobby.h"
#include "mapseed/rmgdialog.h"
#include "runtime/pending.h"
#include "ui/viewhtml.h"
#include "wol/eventsinks.h"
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

// Converted in wave 23b by the middle range (mapseed/rmgdialog.cpp).
void Seam::Generate_Random_Map(void * dialog, bool (*service)())
{
	::Generate_Random_Map(dialog, service); // 0x595FB0
}

// Converted in wave 23b by the middle range (ui/viewhtml.cpp).
bool Seam::View_Html_External(char const * url)
{
	return ::View_Html_External(url); // 0x551630
}

// pending 0x78F7F0 Host_Setup_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Host_Setup_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x78F7F0, dialog, message, wParam, lParam);
}


// pending 0x6B9740 PCX::Load_Bitmap(char const *, unsigned char *, int, int) (?)
int Seam::PCX_Load_Bitmap(PCX * self, char const * name, unsigned char * bitmap, int size, int mode)
{
	return Pending::Call<int>(0x6B9740, self, name, bitmap, size, mode);
}

// pending 0x79DB50 Page_Reply_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Page_Reply_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x79DB50, dialog, message, wParam, lParam);
}

// pending 0x79E520 Buddy_List_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::Buddy_List_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x79E520, dialog, message, wParam, lParam);
}
