// The screens of the online code's main loop (wol/wolscreens.h), wave 23b
// (upper range, fork W1).

#include "platform/systemcall.h"
#include "wol/wolscreens.h"

#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/ladders.h"
#include "wol/profile.h"
#include "wol/shell.h"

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

namespace {

// The menu's pictures put in their controls at its start (inline in both
// procedures): each control asked first, then the picture; set when both
// are had.
void Show_Menu_Pictures(void * dialog)
{
	struct Picture
	{
		int Control;
		char const * File;
	};
	static Picture const pictures[] = {
		{0x746, "gt18.pcx"},     // 0x836070
		{0x748, "wolclan.pcx"},  // 0x83609C
		{0x749, "wolreslk.pcx"}, // 0x835D14
		{0x74A, "wolob.pcx"},    // 0x831DDC
		{0x752, "wolpriv.pcx"},  // 0x8360A8
		{0x75C, "pingg.pcx"},    // 0x835CA8
		{0x75D, "pingy.pcx"},    // 0x835C9C
		{0x75E, "pingr.pcx"},    // 0x835C90
		{0x79E, "number1.pcx"},  // 0x835FBC
		{0x79F, "number0.pcx"},  // 0x835FC8
		{0x7A0, "number0.pcx"},  // 0x835FC8
		{0x7A1, "cooperat.pcx"}, // 0x835FD4
		{0x7A2, "comchief.pcx"}, // 0x835FE4
	};
	for (Picture const & picture : pictures) {
		void * const control = Platform::Get_Dialog_Item(dialog, picture.Control); // 0x7E14A8
		BSurface * const surface = PCX::Instance.GetSurface(picture.File, nullptr); // 0x6BA140 on 0xAC4848
		if (control != nullptr && surface != nullptr) {
			OwnerDraw::SetStaticPCX(control, surface); // 0x603D30
		}
	}
}

// The community page opened (the 0x55F button, inline in both): the URL
// read from the registry; nothing when the key or the value cannot be read.
// The executable also keeps an out-of-line copy no one calls.
// gamemd 0x798360 WOL::Open_Community_Page() (?)
void Open_Community_Page()
{
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "Software\\Westwood\\Yuri's Revenge\\URL", 0x20019,
			&key) != 0) { // RegOpenKeyExA 0x7E100C (KEY_READ); 0x849690
		return;
	}
	char url[0x200];
	unsigned type = 0;
	unsigned size = 0x200;
	long const read = Platform::Registry_Query_Value(key, "Community", &type, url, &size); // RegQueryValueExA 0x7E1008; 0x84CD6C
	Platform::Registry_Close_Key(key); // RegCloseKey 0x7E1004
	if (read != 0) {
		return;
	}
	WOL::Launch_Browser(url, false); // 0x77DC90
}

// The two menus' procedure; `alternative` the 0x11C dialog's (0x7983E0):
// no profile at the start, the 0x6E3 button (the tour) for the 0x6E4 one
// (the information screen).
std::intptr_t Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam, bool alternative)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t control = 0;
		std::memcpy(&control, reinterpret_cast<char const *>(lParam) + 4, sizeof control);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x497: // the dialog's start
		if (!alternative) {
			Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
			if (nick.Length() != 0) { // 0x7B54B0, unsigned
				RefCountPtr loaded;
				PlayerProfile::Load(loaded, nick); // 0x778A20
				if (loaded.Pointer != nullptr) {
					WOL::Show_Profile(*static_cast<PlayerProfile *>(loaded.Pointer), dialog, nick, true); // 0x77A9F0
				}
			} // vtable 0x7F3F44; 0x65D460
		}
		Show_Menu_Pictures(dialog);
		return 0;

	case 0x111: { // WM_COMMAND
		unsigned const id = static_cast<unsigned>(wParam & 0xFFFF);
		int screen = -1;
		switch (id) {
		case 0x55F:
			Open_Community_Page();
			return 0;
		case 0x686:
			screen = 0;
			break;
		case 0x6E0:
			screen = 1;
			break;
		case 0x6E1:
			screen = 4;
			break;
		case 0x6E2:
			session.unknown_0C = 5;  // 0xA8B244
			session.unknown_10 = 0;  // 0xA8B248
			control->End(dialog, 0x6E2); // slot 1
			return 0;
		case 0x6E3:
			if (!alternative) {
				return 0;
			}
			screen = 3;
			break;
		case 0x6E4:
			if (alternative) {
				return 0;
			}
			screen = 6;
			break;
		case 0x771:
			screen = 2;
			break;
		default:
			return 0;
		}
		session.unknown_0C = screen; // 0xA8B244
		control->End(dialog, static_cast<int>(id)); // slot 1
		return 0;
	}

	default:
		return 0;
	}
}

} // namespace

// The online menu's procedure (in the ledger since wave 25b).
// gamemd 0x7988C0 WOL::Selection_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Selection_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Menu_Proc(dialog, message, wParam, lParam, false);
}

// The other online menu's procedure (in the ledger since wave 25b).
// gamemd 0x7983E0 WOL::Selection_Proc_Alt(HWND, UINT, WPARAM, LPARAM) (?)
// gamemd 0x798500 WOL::Selection_Proc_Alt(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x7983E0)
std::intptr_t OPENYR_CALLBACK WOL::Selection_Proc_Alt(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Menu_Proc(dialog, message, wParam, lParam, true);
}

// gamemd 0x7975E0 WOL::Fetch_Server_List() (?)
int WOL::Fetch_Server_List()
{
	Show_Wait_Message(0x10, WideWstring(Wonline_Text("TXT_FETCHING_SERVLIST", 0x5EEC)), false); // 0x84B5D0; 0x734E60, 0x7B66D0; 0x792BE0
	unsigned const sku = SessionClass::Instance.unknown_0C == 3 ? 0x2300 : 0x2900; // 0xA8B244
	return Request_Server_List(sku); // 0x797640
}
