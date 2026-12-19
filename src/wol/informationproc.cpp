// The information screen's procedure (dialog 0x114, 0x799080; wave 24w,
// fork F). Declared in wol/wolscreens.h.

#include "platform/systemcall.h"
#include "wol/wolscreens.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/flowlogin.h"
#include "wol/newnick.h"
#include "wol/profile.h"
#include "wol/waitdialog.h"

#include <cstdint>
#include <cstring>

namespace {

using namespace WOL;

// The selected item's data of a combo box (CB_GETCURSEL, then
// CB_GETITEMDATA of it), `none` when nothing is selected.
std::intptr_t Selected_Data(void * combo, std::intptr_t none)
{
	std::intptr_t data = none;
	std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL; 0x7E14A4
	if (selected != -1) {
		data = Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
	}
	return data;
}

// The nick's profile loaded, `change` made to it and the profile saved
// under the nick, when there is one (the server, locale, side, colour and
// resolution choices).
template<class Change>
void Change_Profile(Change change)
{
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	RefCountPtr profile;
	PlayerProfile::Load(profile, nick); // 0x778A20
	if (profile.Pointer != nullptr) {
		auto & loaded = *static_cast<PlayerProfile *>(profile.Pointer);
		change(loaded);
		loaded.Save(nick); // 0x77A080
	}
} // vtable 0x7F3F44; 0x65D460

// The start (0x497).
void Start(void * dialog)
{
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	void * const nicks = Platform::Get_Dialog_Item(dialog, 0x628); // 0x7E14A8
	UI::ClearComboBox(nicks); // 0x623840
	Platform::Send_Message(nicks, 0x141, 9, 0); // CB_LIMITTEXT
	WideWstring const first(Wonline_Text("GUI:Default", 0x629F)); // 0x84A1AC; 0x734E60, 0x7B66D0
	std::intptr_t const index = Platform::Send_Message(nicks, 0x4C2, 0,
		reinterpret_cast<std::intptr_t>(const_cast<WideWstring &>(first).PeekBuffer())); // 0x7B7140
	Platform::Send_Message(nicks, 0x151, static_cast<std::uintptr_t>(index), -1); // CB_SETITEMDATA
	Platform::Send_Message(nicks, 0x14E, static_cast<std::uintptr_t>(index), 0);  // CB_SETCURSEL
	for (int slot = 1; slot <= 0x20; ++slot) {
		char * name = nullptr;
		char * password = nullptr;
		if (Chat->GetNick(slot, &name, &password) == 0 && name != nullptr && std::strlen(name) != 0) { // 0xAC116C, +0x90
			WideWstring wide;
			{
				Wstring const narrow(name); // 0x7B4630
				wide.FromNarrow(narrow);    // 0x7B7ED0
			} // 0x7B46F0
			std::intptr_t const added = Platform::Send_Message(nicks, 0x4C2, 0,
				reinterpret_cast<std::intptr_t>(wide.PeekBuffer()));
			Platform::Send_Message(nicks, 0x151, static_cast<std::uintptr_t>(added), slot); // CB_SETITEMDATA
		} // 0x7B6760
	}
	Fill_Locale_List(Platform::Get_Dialog_Item(dialog, 0x62A)); // 0x798F50
	GDlgSupp::FillSideCombo(dialog, 0x6A1);  // 0x4E3A00
	GDlgSupp::InitColorChoices();            // 0x4E43C0
	GDlgSupp::FillColorCombo(dialog, 0x6A2); // 0x4E45A0
	Fill_Server_List(Platform::Get_Dialog_Item(dialog, 0x629), true); // 0x7896A0
	RefCountPtr profile;
	PlayerProfile::Load(profile, nick); // 0x778A20
	if (profile.Pointer != nullptr) {
		Show_Profile(*static_cast<PlayerProfile *>(profile.Pointer), dialog, nick, true); // 0x77A9F0
	}
	bool const has = Selected_Data(nicks, -1) != -1;
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), has); // 0x7E14A0
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x687), has);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6FF), has);
	Wstring const automatic = Auto_Login_Persona(); // 0x779B50
	bool const same = automatic == nick;            // 0x7B4780
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6FF), 0xF1, same ? 1 : 0, 0); // BM_SETCHECK
}

// The nick chosen (0x628, CBN_SELCHANGE): its check box hidden while the
// nick and its profile are read, then shown again.
void Nick_Chosen(void * dialog, void * nicks)
{
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	void * const box = Platform::Get_Dialog_Item(dialog, 0x6FF); // 0x7E14A8
	Platform::Send_Message(box, 0x49D, 0, 1); // 0x7E14A4
	Platform::Show_Window(box, 0);            // SW_HIDE; 0x7E1498
	std::intptr_t const slot = Selected_Data(nicks, -1);
	nick.ReleaseBuffer(); // 0x7B5340
	if (slot != -1) {
		char * name = nullptr;
		char * password = nullptr;
		if (Chat->GetNick(static_cast<int>(slot), &name, &password) == 0) { // 0xAC116C, +0x90
			nick = name; // 0x7B48D0
		}
	}
	RefCountPtr profile;
	PlayerProfile::Load(profile, nick); // 0x778A20
	Wstring const automatic = Auto_Login_Persona(); // 0x779B50
	Platform::Enable_Window(box, slot != -1); // 0x7E14A0
	Platform::Send_Message(box, 0xF1, automatic == nick ? 1 : 0, 0); // BM_SETCHECK; 0x7B4780
	Platform::Send_Message(box, 0x49D, 0, 0);
	Platform::Show_Window(box, 5); // SW_SHOW
	Platform::Invalidate_Rect(box, nullptr, 0); // 0x7E149C
	if (profile.Pointer != nullptr) {
		Show_Profile(*static_cast<PlayerProfile *>(profile.Pointer), dialog, nick, false); // 0x77A9F0
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), slot != -1 && nick.Length() > 0); // 0x7B54B0
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x687), slot != -1 && nick.Length() > 0);
} // 0x7B46F0; vtable 0x7F3F44, 0x65D460

// The nick deleted (0x6EB): the selected nick's slot emptied and the nick
// taken off the auto-login and last persona, then the default profile
// shown.
void Delete_Nick(void * dialog)
{
	void * const nicks = Platform::Get_Dialog_Item(dialog, 0x628); // 0x7E14A8
	std::intptr_t const selected = Platform::Send_Message(nicks, 0x147, 0, 0); // CB_GETCURSEL
	if (selected != -1) {
		WideWstring wide; // 0x7B66C0
		OwnerDraw::Get_Combo_Item_Wide_Text(nicks, static_cast<int>(selected), &wide); // 0x624020
		Wstring name;
		name.FromWide(wide); // 0x7B7F90
		name.ToLower();      // 0x7B5B30
		Wstring const automatic = Auto_Login_Persona(); // 0x779B50
		if (name == automatic.LowerCopy()) { // 0x7B5B80, 0x7B4780
			Wstring none(""); // 0x7B4630; 0x889F64
			Set_Auto_Login_Persona(none); // 0x779C90
		}
		Wstring const last = Last_Valid_Persona(); // 0x779DD0
		if (name == last.LowerCopy()) {
			Wstring none("");
			Set_Last_Valid_Persona(none); // 0x779F10
		}
		std::intptr_t const slot = Platform::Send_Message(nicks, 0x150, static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
		if (slot != -1) {
			Chat->SetNick(static_cast<int>(slot), const_cast<char *>(""), const_cast<char *>(""), 1); // +0x94
			Platform::Send_Message(nicks, 0x144, static_cast<std::uintptr_t>(selected), 0); // CB_DELETESTRING
		}
		Platform::Send_Message(nicks, 0x14E, static_cast<std::uintptr_t>(-1), 0); // CB_SETCURSEL
	} // 0x7B46F0 (three), 0x7B6760
	Clear_Profile_Fields(dialog, true); // 0x77A8D0
	Platform::Invalidate_Rect(nicks, nullptr, 0); // 0x7E149C
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), 0); // 0x7E14A0
	Platform::Send_Message(nicks, 0x14E, 0, 0); // CB_SETCURSEL
	RefCountPtr profile;
	PlayerProfile::Default(profile); // 0x778710
	if (profile.Pointer != nullptr) {
		{
			Wstring const none(""); // 0x889F64
			Show_Profile(*static_cast<PlayerProfile *>(profile.Pointer), dialog, none, false); // 0x77A9F0
		}
		void * const box = Platform::Get_Dialog_Item(dialog, 0x6FF);
		Platform::Send_Message(box, 0x49D, 0, 1);
		Platform::Enable_Window(box, 0);
		Platform::Send_Message(box, 0xF1, 0, 0); // BM_SETCHECK
		Platform::Send_Message(box, 0x49D, 0, 0);
		Platform::Invalidate_Rect(box, nullptr, 0);
	}
} // vtable 0x7F3F44; 0x65D460

// The auto-login box clicked (0x6FF): checked, the nick logs in by
// itself; unchecked, the auto-login persona emptied when it is the nick
// (compared lower-cased).
void Auto_Login_Clicked(void * box)
{
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	if (Platform::Send_Message(box, 0xF0, 0, 0) == 1) { // BM_GETCHECK
		Set_Auto_Login_Persona(nick); // 0x779C90
		return;
	}
	Wstring const automatic = Auto_Login_Persona(); // 0x779B50
	bool const same = automatic.LowerCopy() == nick.LowerCopy(); // 0x7B5B80 (the nick's first), 0x7B4780
	if (same) {
		Wstring none(""); // 0x7B4630; 0x889F64
		Set_Auto_Login_Persona(none);
	}
}

std::intptr_t Command(void * dialog, OwnerDraw::DialogControl * control, std::uintptr_t wParam, void * window)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	unsigned const id = static_cast<unsigned>(wParam & 0xFFFF);
	bool const changed = (wParam >> 16) == 1; // CBN_SELCHANGE
	switch (id) {
	case 0x628:
		if (changed) {
			Nick_Chosen(dialog, window);
		}
		return 0;
	case 0x629: // the server
		if (changed) {
			Wstring server; // 0x7B4620
			OwnerDraw::Get_Window_Text(window, &server); // 0x623E40
			Change_Profile([&](PlayerProfile & profile) { Set_Profile_Server(profile, server); }); // 0x77A4A0
		} // 0x7B46F0
		return 0;
	case 0x62A: // the locale
		if (changed) {
			int const locale = static_cast<int>(Selected_Data(window, 0));
			Change_Profile([&](PlayerProfile & profile) { Set_Profile_Locale(profile, locale, 3); }); // 0x77A700
		}
		return 0;
	case 0x686: // back
		session.unknown_0C = 0; // 0xA8B244
		control->End(dialog, 0x686); // slot 1
		return 0;
	case 0x687: // the buddy list
		session.unknown_0C = 5; // 0xA8B244
		session.unknown_10 = 6; // 0xA8B248
		control->End(dialog, 0x687);
		return 0;
	case 0x688:
		Open_Browser_Dialog("Battleclans"); // 0x773E90; 0x84A45C
		return 0;
	case 0x6A1: // the side
		if (changed) {
			int const side = static_cast<int>(Selected_Data(window, -2));
			Change_Profile([&](PlayerProfile & profile) { Set_Profile_Country(profile, side); }); // 0x77A780
		}
		return 0;
	case 0x6A2: // the colour
		if (changed) {
			int const color = static_cast<int>(Selected_Data(window, -2));
			Change_Profile([&](PlayerProfile & profile) { Set_Profile_Color(profile, color); }); // 0x77A7A0
		}
		return 0;
	case 0x6EA:
		New_Nick(dialog); // 0x788B00
		return 0;
	case 0x6EB:
		Delete_Nick(dialog);
		return 0;
	case 0x6EC:
		Open_Browser_Dialog("Manage"); // 0x84A478
		return 0;
	case 0x6FF:
		Auto_Login_Clicked(window);
		return 0;
	case 0x773: // match by resolution
		Change_Profile([&](PlayerProfile & profile) {
			Set_Profile_Match_By_Res(profile, Platform::Send_Message(window, 0xF0, 0, 0) == 1); // BM_GETCHECK; 0x77A760
		});
		return 0;
	case 0x7A3:
		Open_Browser_Dialog("Ladder"); // 0x84A468
		return 0;
	default:
		return 0;
	}
}

} // namespace

// The information screen's procedure (in the ledger since wave 25b).
// gamemd 0x799080 WOL::Information_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Information_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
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
	switch (message) {
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x111: // WM_COMMAND
		return Command(dialog, control, wParam, reinterpret_cast<void *>(lParam));
	case 0x497: // the dialog's start
		Start(dialog);
		return 0;
	case 0x4ED:
		Platform::Show_Window(dialog, 0); // SW_HIDE; 0x7E1498
		OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
		return 0;
	default:
		return 0;
	}
}
