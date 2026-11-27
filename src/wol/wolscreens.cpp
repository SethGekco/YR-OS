// The screens of the online code's main loop (wol/wolscreens.h), wave 23b
// (upper range, fork W1).

#include "wol/wolscreens.h"

#include "game/initialvalues.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/ladders.h"

#include <cstring>

namespace {

char const * Dialog(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

} // namespace

void WOL::Ask_Own_Ladder()
{
	if (NetUtil == nullptr) { // 0xAC1170
		return;
	}
	if (std::strlen(LadderHost) == 0) { // 0xB761A8 (repnz scasb)
		return;
	}
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	if (nick.Length() == 0) { // 0x7B54B0, unsigned
		return;
	}
	NetUtil->RequestLadderList(LadderHost, LadderPort, nick.PeekBuffer(), ProductSKU & 0xFFFF00, -1, 0, 0); // +0x14; 0xB77A90, 0x84A234
	NetUtil->RequestHighscore(LadderHost, LadderPort, const_cast<char *>(nick.PeekBuffer()), ProductSKU & 0xFFFF00); // +0x38
}

// gamemd 0x798DE0 WOL::Run_Online_Menu() (?)
bool WOL::Run_Online_Menu()
{
	WOLAPIOptions options; // Options 0, IsRead false
	options.Read();        // 0x5175F0
	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	Ask_Own_Ladder();
	OwnerDraw::LoadMultiplaySelectionArt(); // 0x72C7E0
	SimpleWonlineDialogControl control;     // 0x624110; vtable 0x7F7624
	if (options.IsBit1Clear()) { // 0x5176B0
		UI::RunDialog(Dialog(0x10E), &Selection_Proc, &control); // 0x6241F0; 0x7988C0
	} else {
		UI::RunDialog(Dialog(0x11C), &Selection_Proc_Alt, &control); // 0x7983E0
	}
	OwnerDraw::UnloadMultiplaySelectionArt(); // 0x72C830
	return SessionClass::Instance.unknown_0C != 0; // 0xA8B244
} // ~SimpleWonlineDialogControl 0x624130

// gamemd 0x799D30 WOL::Run_Information() (?)
int WOL::Run_Information()
{
	int const started = Initialize(); // 0x786390
	if (started != 1) {
		return started;
	}
	Show_Wait_Message(0x10, WideWstring(Wonline_Text("TXT_FETCHING_SERVLIST", 0x5EEC)), false); // 0x84B5D0; 0x792BE0
	unsigned const sku = SessionClass::Instance.unknown_0C == 3 ? 0x2300 : 0x2900; // 0xA8B244
	switch (Request_Server_List(sku)) { // 0x797640
	case 0:
		break;
	case 2:
		return -1;
	default:
		return -2;
	}
	Ask_Own_Ladder();
	OwnerDraw::LoadMyInformationArt(); // 0x72C9C0
	SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
	UI::RunDialog(Dialog(0x114), &Information_Proc, &control); // 0x6241F0; 0x799080
	OwnerDraw::UnloadMyInformationArt(); // 0x72CA10
	return SessionClass::Instance.unknown_0C != 0 ? 1 : 0;
} // ~SimpleWonlineDialogControl 0x624130

// pending 0x7988C0 WOL::Selection_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t WOL::Selection_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x7988C0, dialog, message, wParam, lParam);
}

// pending 0x7983E0 WOL::Selection_Proc_Alt(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t WOL::Selection_Proc_Alt(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x7983E0, dialog, message, wParam, lParam);
}

// pending 0x799080 WOL::Information_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t WOL::Information_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x799080, dialog, message, wParam, lParam);
}
