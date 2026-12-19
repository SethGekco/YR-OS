// The log-in to the chat server (wol/login.h), wave 24w (WOL pass, fork
// L1).

#include "platform/systemcall.h"
#include "wol/login.h"

#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dialogcontrols.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/flowlogin.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/names.h"
#include "wol/newnick.h"
#include "wol/profile.h"
#include "wol/waitdialog.h"
#include "wol/wolmain.h"

#include <cstddef>
#include <cstring>

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

WideChar const * Wonline(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, WonlineFile, line); // 0x734E60
}

char const * Dialog(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The waiting dialog (0xC4) closed with every awaited answer dropped and
// the top dialog's input field (0x540) focused when it has one (inline in
// the executable at each way out).
void Close_Waiting()
{
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0;    // 0xB77DC8
		UI::CloseDialog(dialog, 0); // 0x7757E0
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; 0x7E14A8
	if (field != nullptr) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// A message in NetShare's box (0x5E2CD0: kind 0, the online pump 0x77D710).
void Show_Error(char const * label, int line)
{
	NetShare::Message_Box(Wonline(label, line), 0, &WOL::Service_Pump, false);
}

// strcpy into a record's character field. Modelling: the executable's copy
// runs on past the field for a longer text; here the bytes up to the end
// of the record (`room` from the field) are written as it writes them and
// the rest dropped.
void Copy_Text(char * field, std::size_t room, char const * text)
{
	std::size_t const length = std::strlen(text) + 1;
	std::memcpy(field, text, length < room ? length : room);
}

// WaitForMultipleObjects on the eighteen events, 100 ms at a time with the
// pump between, for at most 30 s (0x102 then).
unsigned Wait_For_Event()
{
	int remaining = 30000;
	unsigned result = WOL::Wait_Events(WOL::Events, 18, 100); // 0x7E113C
	while (result == 0x102) {
		remaining -= 100;
		if (remaining <= 0) {
			return 0x102;
		}
		WOL::Pump(); // 0x77F900
		result = WOL::Wait_Events(WOL::Events, 18, 100);
	}
	// Modelling: an answer past the events (WAIT_FAILED) resets the word
	// the executable reads around the array, never one of the events (null
	// here: nothing).
	WOL::Reset_Event(result < 18 ? WOL::Events[result] : nullptr); // 0x7E1178
	return result;
}

void Reset_All_Events()
{
	for (void * const event : WOL::Events) { // 0xB73684 to 0xB736CC
		WOL::Reset_Event(event);
	}
}

} // namespace

// gamemd 0x7864C0 WOL::Connect_Server(TServer &) (?)
bool WOL::Connect_Server(TServer & server)
{
	Wstring & nick = InitialValues::g_b73e40; // 0xB73E40
	Copy_Text(server.login, sizeof(TServer) - offsetof(TServer, login), nick.PeekBuffer());                    // +0xE4; 0x7B5400
	Copy_Text(server.password, sizeof(TServer) - offsetof(TServer, password), InitialValues::g_b7778c.PeekBuffer()); // +0xEE; 0xB7778C
	Reset_All_Events();
	Show_Wait_Message(0x10, WideWstring(Wonline("TXT_CONNECTING_SERVER", 0x25E6)), false); // 0x84B430; 0x792BE0
	Chat->RequestConnection(&server, 0x14, MangleNick); // 0xAC116C +0x14; 0x84A238 & 0xFF
	int countdown = 0x14;
	for (;;) {
		unsigned const result = Wait_For_Event();
		if (result == 0x102) {
			Close_Waiting();
			return false;
		}
		if (result == EventAbort) {
			Close_Waiting();
			return false;
		}
		if (result == EventError) {
			Show_Error("TXT_CANT_CONNECT", 0x25F3); // 0x84A5BC
			Close_Waiting();
			return false;
		}
		if (result == 0x12) {
			Close_Waiting();
			return false;
		}
		int const before = countdown--;
		if (before < 0) {
			Show_Error("TXT_CANT_CONNECT", 0x25FA);
			Close_Waiting();
			return false;
		}
		if (result == 2) {
			break;
		}
	}
	Close_Waiting();
	Chat->SetClientVersion(0x10010); // +0xD4
	AwaitingConnection = false;      // 0xB77DC0
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	session.Read_Settings();                         // 0x6980C0
	WOLAPIOptions options; // both words zeroed
	options.Read();        // 0x5175F0
	RefCountPtr holder;    // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
	if (options.IsBit1Clear()) { // 0x5176B0
		RefCountPtr loaded;
		PlayerProfile::Load(loaded, nick); // 0x778A20
		holder.Assign(loaded.Pointer);     // 0x65D480
	} else {
		holder.Assign(HeldProfile.Pointer); // 0xB75E4C
	}
	auto * profile = static_cast<PlayerProfile *>(holder.Pointer);
	PlayerProfile fallback;
	if constexpr (Fixes::Enabled) {
		// FIX ConnectNullProfile: with bit 1 of the online options set and
		// no profile held the executable reads and writes the profile
		// through null (a fault); this takes an empty profile instead.
		if (profile == nullptr) {
			profile = &fallback;
		}
	}
	if (session.unknown_0C == 4 || session.unknown_0C == 5) { // 0xA8B244
		Set_Profile_Server(*profile, Server_Host(server)); // inline host; 0x77A4A0
		if (options.IsBit1Clear()) {
			profile->Save(nick); // 0x77A080
		}
	}
	Copy_Text(session.Handle, sizeof(session.Handle), nick.PeekBuffer()); // +0x148, 0xA8B380 (strcpy, unbounded)
	session.SetSide(profile->Country, false); // +0x1C; 0x69B760
	session.SetColor(profile->Color, false);  // +0x20; 0x69B7E0
	session.Write_Settings();                 // 0x6990A0
	Set_Last_Valid_Persona(nick);             // 0x779F10
	// Ask_Own_Ladder's calls inline, without its nick test.
	if (NetUtil != nullptr && std::strlen(LadderHost) != 0) { // 0xAC1170; 0xB761A8
		NetUtil->RequestLadderList(LadderHost, LadderPort, nick.PeekBuffer(), ProductSKU & 0xFFFF00, -1, 0, 0); // +0x14; 0xB77A90, 0x84A234
		NetUtil->RequestHighscore(LadderHost, LadderPort, nick.PeekBuffer(), ProductSKU & 0xFFFF00); // +0x38
	}
	Reset_All_Events();
	TUser user; // 0x1B words zeroed
	Copy_Text(user.name, sizeof(TUser) - offsetof(TUser, name), nick.PeekBuffer()); // +0x24
	Chat->RequestUserLocale(&user); // +0xBC
	for (;;) {
		unsigned const result = Wait_For_Event();
		if (result == 0x102 || result == EventAbort || result == 0x12) {
			Close_Waiting();
			break;
		}
		if (result == EventError) {
			Show_Error("TXT_WDT_NET_ERR", 0x264F); // 0x84B420
			Close_Waiting();
			break;
		}
		if (result == 14) {
			break;
		}
	}
	Wstring const lowered = nick.LowerCopy(); // 0x7B5B80
	bool listed = false;
	for (auto const * node = Locales.Table[Locales.KeyHash(lowered)]; node != nullptr; node = node->Next) { // 0xB76530, its hash 0xB76548
		if (node->Key == lowered) { // 0x7B4780
			listed = true;
			break;
		}
	}
	int locale = 0;
	if (listed) {
		int * found = nullptr;
		if (Locales.FindValue(lowered, &found) && found != nullptr) { // 0x7AE180
			locale = *found;
		}
	}
	if (listed && locale != 0) {
		if (profile == nullptr || profile->Locale == locale) { // +0x10
			return true;
		}
		if (profile->Locale == 0) {
			Set_Profile_Locale(*profile, locale, 2); // 0x77A700
			profile->Save(nick);
		}
		int const kept = profile->Locale;
		Chat->RequestSetLocale(kept);   // +0xB8
		Chat->RequestUserLocale(&user); // +0xBC
		int removed = 0;
		if (Locales.Remove(lowered, &removed)) { // 0x7AE1F0
			Locales.Insert(lowered, kept);        // 0x7ACBE0
		}
		return true;
	}
	if (profile == nullptr || (locale = profile->Locale) == 0) {
		int answer = 0;
		{
			SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
			answer = UI::RunDialog(Dialog(0xFE), &Locale_Query_Proc, &control); // 0x6241F0; 0x796B90
		} // 0x624130 for a negative answer, else 0x77D1F0
		locale = answer < 0 ? 0 : answer;
		if (profile != nullptr) {
			Set_Profile_Locale(*profile, locale, 3);
			profile->Save(nick);
		}
		if (locale == 0) {
			return true;
		}
	}
	Chat->RequestSetLocale(locale);
	Chat->RequestUserLocale(&user);
	// Quirk kept: the nick is not in the table on this way, so Remove finds
	// nothing and the locale is not kept.
	int removed = 0;
	if (Locales.Remove(lowered, &removed)) {
		Locales.Insert(lowered, locale);
	}
	return true;
}

// The locale question's procedure, read from the disassembly (in the
// ledger since wave 25b).
// gamemd 0x796B90 WOL::Locale_Query_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Locale_Query_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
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
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0; // unlike the other online procedures, 0 here
	case 0x82: // WM_NCDESTROY
		OwnerDraw::FreeCacheSurface(dialog); // 0x6223C0
		return 0;
	case 0x497: { // the online dialogs' set-up message
		Platform::Send_Dialog_Item_Message(dialog, 0x3F0, 0x184, 0, 0); // 0x7E1490; LB_RESETCONTENT
		int count = 0;
		Chat->GetLocaleCount(&count); // 0xAC116C +0xD0
		if (count <= 0) {
			return 0;
		}
		void * const list = Platform::Get_Dialog_Item(dialog, 0x3F0); // 0x7E14A8
		for (int locale = count - 1; locale >= 0; --locale) {
			WideWstring const name = Locale_Name(locale); // 0x780A00
			// The wide name goes to %hs: its first letter is logged.
			Debug::Log("Adding country: %hs\n", reinterpret_cast<char const *>(name.PeekBuffer())); // 0x4068E0; 0x84CBF0
			std::intptr_t const row = Platform::Send_Message(list, locale < 2 ? 0x4CC : 0x4CD, 0,
				reinterpret_cast<std::intptr_t>(name.PeekBuffer())); // 0x7E14A4; 0x7B7100
			Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(row), locale); // LB_SETITEMDATA
		}
		Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(-1), 0); // LB_SETCURSEL: none
		return 0;
	}
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: { // IDOK: the chosen row's locale, 0 for none
			void * const list = Platform::Get_Dialog_Item(dialog, 0x3F0);
			std::intptr_t const row = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
			std::intptr_t locale = 0;
			if (row != -1) {
				locale = Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(row), 0); // LB_GETITEMDATA
			}
			control->End(dialog, static_cast<int>(locale)); // slot 1
			return 0;
		}
		case 2: // IDCANCEL
			control->End(dialog, 0);
			return 0;
		case 0x3F0: {
			unsigned const code = static_cast<unsigned>(wParam >> 16) & 0xFFFF;
			if (code != 1) { // LBN_SELCHANGE
				return 0;
			}
			// OK (the control whose id is the notification code, 1) enabled
			// while a row is chosen.
			bool const chosen = Platform::Send_Message(reinterpret_cast<void *>(lParam), 0x188, 0, 0) != -1;
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, static_cast<int>(code)), chosen ? 1 : 0); // 0x7E14A0
			return 0;
		}
		default:
			return 0;
		}
	default:
		return 0;
	}
}

// The locale question run (dialog 0xFE with a SimpleWonlineDialogControl,
// Locale_Query_Proc), read from the disassembly (in the ledger since wave
// 25b). A negative answer is 0.
// gamemd 0x796B30 WOL::Ask_Locale() (?)
int WOL::Ask_Locale()
{
	SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
	int const answer = UI::RunDialog(Dialog(0xFE), &Locale_Query_Proc, &control); // 0x6241F0
	return answer < 0 ? 0 : answer;
} // 0x624130

namespace {

// The save-password check box (0x72D) set to `checked`, disabled, between
// the owner-draw redraw holds (message 0x49D, 1 then 0); `hide` also hides
// it first and shows it again (the nick field's edits).
void Show_Save_Box(void * dialog, bool checked, bool hide)
{
	void * const box = Platform::Get_Dialog_Item(dialog, 0x72D);
	if (hide) {
		Platform::Show_Window(box, 0); // 0x7E1498: SW_HIDE
	}
	Platform::Send_Message(box, 0x49D, 0, 1);
	Platform::Send_Message(box, 0xF1, checked ? 1 : 0, 0); // BM_SETCHECK
	Platform::Enable_Window(box, 0);
	if (!hide) {
		Platform::Invalidate_Rect(box, nullptr, 0); // 0x7E149C
	}
	Platform::Send_Message(box, 0x49D, 0, 0);
	if (hide) {
		Platform::Show_Window(box, 5); // SW_SHOW
		Platform::Invalidate_Rect(box, nullptr, 0);
	}
}

// Forget (0x6EB) enabled with a nick, log in (0x539) when `ready`.
void Enable_Buttons(void * dialog, bool ready)
{
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), InitialValues::g_b73e40.Length() != 0 ? 1 : 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x539), ready ? 1 : 0);
}

// A nick of `nick`'s length and a password of eight letters.
bool Ready(Wstring const & nick)
{
	return nick.Length() > 0 && InitialValues::g_b7778c.Length() == 8;
}

// The stored nick (GetNick, slots 1 to 32) equal to `text` ignoring case
// taken as the nick with its password, not mangled: true. Modelling: the
// executable's pointers start as whatever its stack slots held; nothing
// reads them before GetNick answers 0.
bool Take_Stored_Nick(char const * text)
{
	char * stored = nullptr;
	char * storedPassword = nullptr;
	for (int slot = 1; slot <= 32; ++slot) {
		if (WOL::Chat->GetNick(slot, &stored, &storedPassword) == 0 && stored != nullptr && std::strlen(stored) != 0
			&& Game_stricmp(text, stored) == 0) { // 0xAC116C +0x90; 0x7C8D20
			InitialValues::g_b73e40 = stored;        // 0x7B48D0
			InitialValues::g_b7778c = storedPassword;
			WOL::MangleNick = 0;                     // 0x84A238
			return true;
		}
	}
	return false;
}

// The chosen row's item data of the combo box `id` (`none` without a
// choice).
std::intptr_t Chosen_Data(void * dialog, int id, std::intptr_t none)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	std::intptr_t const row = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
	return row != -1 ? Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(row), 0) : none; // CB_GETITEMDATA
}

// The row of the combo box `id` whose item data is `value` selected (the
// first; none when no row has it).
void Select_Data(void * dialog, int id, int value)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	std::intptr_t const count = Platform::Send_Message(combo, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t row = 0; row < count; ++row) {
		if (Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(row), 0) == value) {
			Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(row), 0); // CB_SETCURSEL
			return;
		}
	}
}

// Message 0x497: the fields set up.
void Set_Up_Fields(void * dialog)
{
	Wstring & nick = InitialValues::g_b73e40;
	Wstring & password = InitialValues::g_b7778c;
	WOL::LoginFieldsBusy = true;
	void * const combo = Platform::Get_Dialog_Item(dialog, 0x628);
	void * const field = Platform::Get_Dialog_Item(dialog, 0x72C);
	Platform::Send_Message(combo, 0x4D1, 1, 0);
	Platform::Send_Message(field, 0x4D1, 1, 0);
	Platform::Send_Message(combo, 0xC5, 9, 0); // EM_LIMITTEXT
	Platform::Send_Message(field, 0xC5, 8, 0);
	UI::ClearComboBox(combo);                   // 0x623840
	Platform::Send_Message(combo, 0x141, 9, 0); // CB_LIMITTEXT
	char * stored = nullptr;
	char * storedPassword = nullptr;
	for (int slot = 1; slot < 32; ++slot) { // Quirk kept: slot 32 is not listed
		if (WOL::Chat->GetNick(slot, &stored, &storedPassword) == 0 && stored != nullptr && std::strlen(stored) != 0) {
			std::intptr_t const row = Platform::Send_Message(combo, 0x4BC, 0, reinterpret_cast<std::intptr_t>(stored));
			Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(row), slot); // CB_SETITEMDATA
		}
	}
	Wstring const kept(nick); // 0x7B4690
	password.ReleaseBuffer();
	bool const found = Take_Stored_Nick(nick.PeekBuffer()); // 0x7B5440
	if (!found) {
		nick.ReleaseBuffer();
		nick = kept; // 0x7B4940
	}
	Platform::Send_Message(combo, 0x4B4, 0, reinterpret_cast<std::intptr_t>(nick.PeekBuffer()));
	if (nick.Length() > 0) {
		Platform::Send_Message(field, 0x4B4, 0, reinterpret_cast<std::intptr_t>(password.PeekBuffer()));
		WOL::MangleNick = 0;
	}
	bool const ready = Ready(nick);
	Show_Save_Box(dialog, found, false);
	Enable_Buttons(dialog, ready);
	WOLAPIOptions options; // both words zeroed
	options.Read();        // 0x5175F0
	if (!options.IsBit1Clear()) { // 0x5176B0: the profile's fields (dialog 0x11D)
		WOL::Fill_Locale_List(Platform::Get_Dialog_Item(dialog, 0x62A)); // 0x798F50
		GDlgSupp::FillSideCombo(dialog, 0x6A1);                          // 0x4E3A00
		auto const * held = static_cast<PlayerProfile const *>(WOL::HeldProfile.Pointer); // 0xB75E4C
		PlayerProfile const fallback;
		if constexpr (Fixes::Enabled) {
			// FIX LoginFieldsNullProfile: with no profile held the
			// executable reads its country and colour through null (a fault)
			// once the combo boxes have rows; this matches an empty
			// profile's instead.
			if (held == nullptr) {
				held = &fallback;
			}
		}
		Select_Data(dialog, 0x6A1, held->Country); // +0x1C
		GDlgSupp::InitColorChoices();              // 0x4E43C0
		GDlgSupp::FillColorCombo(dialog, 0x6A2);   // 0x4E45A0
		Select_Data(dialog, 0x6A2, held->Color);   // +0x20
		WOL::Fill_Server_List(Platform::Get_Dialog_Item(dialog, 0x629), true); // 0x7896A0
	}
	WOL::LoginFieldsBusy = false;
}

// The nick combo box's notifications (0x628): a typed change (CBN_EDITCHANGE
// in dialog 0x10F, EN_CHANGE in 0x11D) or a chosen row (CBN_SELCHANGE, in
// 0x10F only).
void Nick_Changed(void * dialog, unsigned code, std::intptr_t lParam)
{
	Wstring & nick = InitialValues::g_b73e40;
	Wstring & password = InitialValues::g_b7778c;
	bool const full = UI::FindDialog(0x11D) != nullptr; // 0x775940
	void * const combo = reinterpret_cast<void *>(lParam);
	if (code == 1) { // CBN_SELCHANGE
		if (full) {
			return;
		}
		WOL::LoginFieldsBusy = true;
		nick.ReleaseBuffer();
		password.ReleaseBuffer();
		void * const field = Platform::Get_Dialog_Item(dialog, 0x72C);
		WOL::MangleNick = 1;
		Platform::Send_Message(field, 0x4B4, 0, reinterpret_cast<std::intptr_t>(password.PeekBuffer()));
		bool checked = WOL::SaveNick; // 0xB77E68
		std::intptr_t const row = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		if (row != -1) {
			std::intptr_t const slot = Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(row), 0);
			if (slot > 0 && slot <= 32) {
				OwnerDraw::Get_Combo_Item_Text(combo, static_cast<int>(row), &nick); // 0x623FC0
				char * stored = nullptr;
				// Quirk kept: the password pointer's slot is the argument's
				// (lParam, the combo box), and GetNick's answer is not looked
				// at: one that fails without writing it has the handle read as
				// the password.
				char * storedPassword = reinterpret_cast<char *>(lParam);
				long const got = WOL::Chat->GetNick(static_cast<int>(slot), &stored, &storedPassword); // +0x90
				if constexpr (Fixes::Enabled) {
					// FIX LoginNickUnchecked: a failed GetNick leaves the
					// password empty here instead of reading the combo box's
					// handle as text.
					if (got != 0) {
						storedPassword = nullptr;
					}
				}
				static_cast<void>(got);
				password = storedPassword;
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72C), 0x4B4, 0,
					reinterpret_cast<std::intptr_t>(password.PeekBuffer()));
				WOL::MangleNick = 0;
				checked = true;
			}
		}
		bool const ready = Ready(nick);
		void * const box = Platform::Get_Dialog_Item(dialog, 0x72D);
		Platform::Send_Message(box, 0xF1, checked ? 1 : 0, 0); // BM_SETCHECK
		Platform::Enable_Window(box, 0);
		Platform::Invalidate_Rect(box, nullptr, 0);
		Enable_Buttons(dialog, ready);
		WOL::LoginFieldsBusy = false;
		return;
	}
	if (code != 5 && code != 0x300) {
		return;
	}
	if ((code == 0x300 && !full) || (code == 5 && full) || WOL::LoginFieldsBusy) {
		return;
	}
	Wstring text; // 0x7B4620
	OwnerDraw::Get_Window_Text(combo, &text); // 0x623E40
	password.ReleaseBuffer();
	bool checked = true;
	if (!Take_Stored_Nick(text.PeekBuffer())) {
		nick.ReleaseBuffer();
		checked = WOL::SaveNick;
		nick = text;
	}
	WOL::LoginFieldsBusy = true;
	void * const field = Platform::Get_Dialog_Item(dialog, 0x72C);
	Platform::Send_Message(field, 0x4B4, 0, reinterpret_cast<std::intptr_t>(password.PeekBuffer()));
	Platform::Invalidate_Rect(field, nullptr, 0);
	WOL::LoginFieldsBusy = false;
	bool const ready = Ready(nick);
	Show_Save_Box(dialog, checked, true);
	Enable_Buttons(dialog, ready);
}

// The password field's EN_CHANGE (0x72C).
void Password_Changed(void * dialog, unsigned code, std::intptr_t lParam)
{
	if (code != 0x300 || WOL::LoginFieldsBusy) {
		return;
	}
	WOL::MangleNick = 1;
	OwnerDraw::Get_Window_Text(reinterpret_cast<void *>(lParam), &InitialValues::g_b7778c);
	Wstring text;
	OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x628), &text);
	bool const ready = Ready(text);
	void * const box = Platform::Get_Dialog_Item(dialog, 0x72D);
	Platform::Send_Message(box, 0x49D, 0, 1);
	Platform::Enable_Window(box, ready ? 1 : 0);
	Platform::Invalidate_Rect(box, nullptr, 0);
	Platform::Send_Message(box, 0x49D, 0, 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x539), ready ? 1 : 0);
}

// Forget (0x6EB): the nick's row dropped with its slot emptied (SetNick
// with empty texts) and the personas that were it cleared; the fields
// emptied.
void Forget_Nick(void * dialog)
{
	Wstring & nick = InitialValues::g_b73e40;
	char none[] = ""; // 0x889F64
	WOL::LoginFieldsBusy = true;
	void * const combo = Platform::Get_Dialog_Item(dialog, 0x628);
	std::intptr_t const row = Platform::Send_Message(combo, 0x4B9, static_cast<std::uintptr_t>(-1),
		reinterpret_cast<std::intptr_t>(nick.PeekBuffer())); // the owner-draw exact search from the top
	if (row != -1) {
		Wstring text;
		OwnerDraw::Get_Combo_Item_Text(combo, static_cast<int>(row), &text);
		text.ToLower(); // 0x7B5B30
		Wstring const persona = WOL::Auto_Login_Persona();
		if (text == persona.LowerCopy()) { // 0x7B5B80; 0x7B4780
			Wstring empty(none);
			WOL::Set_Auto_Login_Persona(empty);
		}
		Wstring const last = WOL::Last_Valid_Persona();
		if (text == last.LowerCopy()) {
			Wstring empty(none);
			WOL::Set_Last_Valid_Persona(empty); // 0x779F10
		}
		std::intptr_t const slot = Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(row), 0); // CB_GETITEMDATA
		Platform::Send_Message(combo, 0x144, static_cast<std::uintptr_t>(row), 0); // CB_DELETESTRING
		WOL::Chat->SetNick(static_cast<int>(slot), none, none, 1); // +0x94
	}
	Platform::Send_Message(combo, 0x4B4, 0, reinterpret_cast<std::intptr_t>(none));
	Platform::Invalidate_Rect(combo, nullptr, 0);
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72C), 0x4B4, 0, reinterpret_cast<std::intptr_t>(none));
	nick.ReleaseBuffer();
	InitialValues::g_b7778c.ReleaseBuffer();
	WOL::MangleNick = 1;
	void * const box = Platform::Get_Dialog_Item(dialog, 0x72D);
	Platform::Enable_Window(box, 0);
	Platform::Invalidate_Rect(box, nullptr, 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6EB), 0);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x539), 0);
	WOL::LoginFieldsBusy = false;
}

// HeldProfile while the profile's fields are shown (dialog 0x11D open),
// else null.
PlayerProfile * Fields_Profile()
{
	if (UI::FindDialog(0x11D) == nullptr) { // 0x775940
		return nullptr;
	}
	return static_cast<PlayerProfile *>(WOL::HeldProfile.Pointer); // 0xB75E4C
}

// WM_COMMAND.
void Login_Command(void * dialog, OwnerDraw::DialogControl * control, std::uintptr_t wParam, std::intptr_t lParam)
{
	unsigned const code = static_cast<unsigned>(wParam >> 16) & 0xFFFF;
	switch (wParam & 0xFFFF) {
	case 0x539: // log in
		control->End(dialog, 0x539); // slot 1
		return;
	case 0x686: // cancel
		control->End(dialog, 2);
		return;
	case 0x628:
		Nick_Changed(dialog, code, lParam);
		return;
	case 0x629: // the server (any notification)
		if (PlayerProfile * const held = Fields_Profile()) {
			Wstring text;
			OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x629), &text);
			WOL::Set_Profile_Server(*held, text); // 0x77A4A0
		}
		return;
	case 0x62A: // the locale
		if (PlayerProfile * const held = Fields_Profile()) {
			WOL::Set_Profile_Locale(*held, static_cast<int>(Chosen_Data(dialog, 0x62A, 0)), 3); // 0x77A700
		}
		return;
	case 0x6A1: // the side, random (-2) without a choice
		if (PlayerProfile * const held = Fields_Profile()) {
			WOL::Set_Profile_Country(*held, static_cast<int>(Chosen_Data(dialog, 0x6A1, -2))); // 0x77A780
		}
		return;
	case 0x6A2: // the colour
		if (PlayerProfile * const held = Fields_Profile()) {
			WOL::Set_Profile_Color(*held, static_cast<int>(Chosen_Data(dialog, 0x6A2, -2))); // 0x77A7A0
		}
		return;
	case 0x6EA: // a new nick
		WOL::New_Nick(dialog); // 0x788B00
		return;
	case 0x6EB:
		Forget_Nick(dialog);
		return;
	case 0x6EC: // the account pages
		WOL::Open_Browser_Dialog("Manage"); // 0x773E90; 0x84A478
		return;
	case 0x72C:
		Password_Changed(dialog, code, lParam);
		return;
	case 0x72D: // save the password
		WOL::SaveNick = Platform::Send_Message(reinterpret_cast<void *>(lParam), 0xF0, 0, 0) == 1; // BM_GETCHECK
		return;
	default:
		return;
	}
}

} // namespace

// The log-in dialog's procedure, read from the disassembly (in the ledger
// since wave 25b).
// gamemd 0x799EA0 WOL::Login_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// gamemd 0x79A7E0 WOL::Login_Proc(HWND, UINT, WPARAM, LPARAM) (?) (no function starts there: part of 0x799EA0)
std::intptr_t OPENYR_CALLBACK WOL::Login_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<OwnerDraw::DialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: // WM_COMMAND
		Login_Command(dialog, control, wParam, lParam);
		return 0;
	case 0x497: // the online dialogs' set-up message
		Set_Up_Fields(dialog);
		return 0;
	case 0x4DA: { // return in a field: log in when the fields allow it
		OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x72C), &InitialValues::g_b7778c);
		Wstring text;
		OwnerDraw::Get_Window_Text(Platform::Get_Dialog_Item(dialog, 0x628), &text);
		if (text.Length() > 0 && InitialValues::g_b7778c.Length() == 8) {
			Platform::Post_Message(Platform::Get_Dialog_Item(dialog, 0x539), 0xF5, 0, 0); // 0x7E14AC; BM_CLICK
		}
		return 0;
	}
	case 0x4DB: { // tab: the dialog's child holding lParam passes the focus on
		bool const previous = wParam != 0;
		void * child = reinterpret_cast<void *>(lParam);
		void * parent = Platform::Get_Parent(child); // 0x7E14EC
		while (parent != nullptr) {
			if (child == nullptr) {
				return 0;
			}
			if (parent == dialog) {
				break;
			}
			child = parent;
			parent = Platform::Get_Parent(parent);
		}
		if (child != nullptr) {
			OwnerDraw::Focus_Next_Tab_Item(child, previous); // 0x600C70
		}
		return 0;
	}
	case 0x4ED: // hidden, its control image wanted
		Platform::Show_Window(dialog, 0);
		OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
		return 0;
	default:
		return 0;
	}
}

bool WOL::LoginFieldsBusy = false; // 0xB77EA0

// gamemd 0x787010 WOL::Log_In() (?)
int WOL::Log_In()
{
	bool failed = false; // [esp+0x13]
	int answer = 0;      // [esp+0x20]
	LoginResult = 0;     // 0xB77DF8
	int const started = Initialize(); // 0x786390
	if (started != 1) {
		return started;
	}
	Channel = TChannel{};        // 0xB76B10, 0x43 words zeroed
	JoiningChannel = TChannel{}; // 0xB73BE8, 0x43 words zeroed
	LobbyChannels.Count = 0;     // 0xB73E10
	Channels.Count = 0;          // 0xB76AE0
	Users.Count = 0;             // 0xB77900
	ChannelJoinPending = 0;      // 0xB77DD0
	Show_Wait_Message(0x10, WideWstring(Wonline("TXT_FETCHING_SERVLIST", 0x5EEC)), false); // 0x84B5D0; 0x792BE0
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const listed = Request_Server_List(session.unknown_0C == 3 ? 0x2300 : 0x2900); // 0xA8B244; 0x797640
	if (listed != 0) {
		failed = true;
		answer = listed == 2 ? -1 : -2;
	}
	WOLAPIOptions options; // both words zeroed
	options.Read();        // 0x5175F0
	if (failed) {
		Close_Waiting();
		AwaitingConnection = true; // 0xB77DC0
		return answer;
	}
	Wstring & nick = InitialValues::g_b73e40;     // 0xB73E40
	Wstring & password = InitialValues::g_b7778c; // 0xB7778C
	if (options.IsBit0Clear()) { // 0x5176A0: the auto log-in
		Wstring persona = Auto_Login_Persona(); // 0x779B50
		if (persona.Length() > 0) {                    // 0x7B54B0
			password.ReleaseBuffer();                  // 0x7B5340
			char * stored = nullptr;                   // [esp+0x24]
			char * storedPassword = nullptr;           // [esp+0x2C]
			bool found = false;
			for (int slot = 1; slot <= 32; ++slot) {
				if (Chat->GetNick(slot, &stored, &storedPassword) == 0 && stored != nullptr && std::strlen(stored) != 0
					&& Game_stricmp(persona.PeekBuffer(), stored) == 0) { // 0xAC116C +0x90; 0x7B5440, 0x7C8D20
					found = true;
					break;
				}
			}
			if (!found) {
				nick.ReleaseBuffer();
			} else {
				nick = stored;             // 0x7B48D0
				password = storedPassword;
				MangleNick = 0;            // 0x84A238
				int index = -1;
				{
					RefCountPtr holder; // rc_ptr<PlayerProfile> (vtable 0x7F3F44)
					PlayerProfile::Load(holder, persona); // 0x778A20
					auto const * profile = static_cast<PlayerProfile const *>(holder.Pointer);
					// The profile's server looked up from index 1 (Find_Server's
					// loop, inline in the executable).
					if (session.unknown_0C == 3 || session.unknown_0C == 1 || session.unknown_0C == 2) {
						int const match = profile != nullptr ? Find_Server(profile->Server) : -1; // +0x0C
						index = match != -1 ? match : ServerIndex; // 0xB76468
					} else if (profile != nullptr) {
						index = profile->Server.Length() == 0 ? ServerIndex : Find_Server(profile->Server);
					}
				} // 0x65D460
				if (index != -1) {
					ServerIndex = index;
					TServer * server = nullptr;
					if (index >= 1 && index < Servers.Count && Servers.Peek(&server, index) && Connect_Server(*server)) { // 0xB778D8; 0x7AC9D0; 0x7864C0
						return 1;
					}
					failed = Show_Login_Error(); // 0x786EF0
				}
			}
		}
	}
	if (nick.Length() == 0 && options.IsBit1Clear()) { // 0x5176B0
		nick = Last_Valid_Persona(); // 0x779DD0; 0x7B4940
	}
	{
		Wstring none(""); // 0x889F64; 0x7B4630
		Set_Auto_Login_Persona(none); // 0x779C90
	}
	if (failed) {
		return 0;
	}
	Debug::Log("Creating login dlg\n"); // 0x4068E0; 0x84B5BC
	bool connected = false;
	{
		SimpleWonlineDialogControl control; // 0x624110; vtable 0x7F7624
		unsigned const id = options.IsBit1Clear() ? 0x10F : 0x11D; // 0x11D: the profile's fields too
		OwnerDraw::LoadLoginArt();            // 0x72C600
		Draw_Dialog_Frame(nullptr, true);     // 0x52FEC0
		void * const dialog = UI::BeginDialog(Dialog(id), &Login_Proc, reinterpret_cast<std::intptr_t>(&control)); // 0x622650; 0x799EA0
		UI::FocusOnWindow(dialog);            // 0x622800
		bool const passwordNext = nick.Length() > 0 && password.Length() == 0;
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, passwordNext ? 0x72C : 0x628)); // 0x7E14A8; 0x7E13CC
		while (!control.IsDone() && !Pump() && !UI::Updated()) { // 0x6241C0; 0x77F900; 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(dialog);          // 0x622720
		OwnerDraw::UnloadLoginArt();    // 0x72C650
		if (control.GetResult() == 2) { // 0x6241D0: cancelled
			failed = true;
		} else {
			Pump();
			AwaitingConnection = false;
			WOLAPIOptions chosen; // both words zeroed
			chosen.Read();
			RefCountPtr holder; // 0x65D430
			if (chosen.IsBit1Clear()) {
				RefCountPtr loaded;
				PlayerProfile::Load(loaded, nick); // 0x778A20
				holder.Assign(loaded.Pointer);     // 0x65D480
			} else {
				holder.Assign(HeldProfile.Pointer); // 0xB75E4C
			}
			auto * profile = static_cast<PlayerProfile *>(holder.Pointer);
			PlayerProfile fallback;
			if constexpr (Fixes::Enabled) {
				// FIX LoginNullProfile: with bit 1 of the online options set and
				// no profile held the executable reads the profile's server and
				// locale through null (a fault); this takes an empty profile
				// instead.
				if (profile == nullptr) {
					profile = &fallback;
				}
			}
			// The profile's server looked up from index 1 (Find_Server's loop,
			// inline in the executable); found, it is ServerIndex.
			int const match = Find_Server(profile->Server); // +0x0C
			if (match != -1) {
				ServerIndex = match;
			}
			if (ServerIndex >= Servers.Count) {
				ServerIndex = -1;
			}
			bool usable = true;
			if (ServerIndex == -1) {
				if (Servers.Count <= 1) {
					usable = false;
				} else {
					ServerIndex = 1;
				}
			} else if (ServerIndex < 1) {
				usable = false;
			}
			if (usable && ServerIndex < Servers.Count && Connect_Server(Servers.Items[ServerIndex])) { // 0xB778E0, 0xF8 bytes each
				connected = true;
				if (SaveNick && chosen.IsBit1Clear()) { // 0xB77E68
					Store_Nick(static_cast<Wstring const &>(nick).PeekBuffer(), static_cast<Wstring const &>(password).PeekBuffer(),
						MangleNick != 0, profile->Locale); // 0x7B5400; 0x789500; +0x10
					session.Write_Settings(); // 0x6990A0
				}
				if (chosen.IsBit0Clear() && Ask_Auto_Login()) { // 0x779730
					Draw_Dialog_Frame(nullptr, true);
					SimpleWonlineDialogControl question;
					OwnerDraw::LoadAutoLoginQueryArt(); // 0x72BCA0
					UI::RunDialog(Dialog(0x112), &Auto_Login_Query_Proc, &question); // 0x6241F0; 0x79AE00
					OwnerDraw::UnloadAutoLoginQueryArt(); // 0x72BCF0
				} // 0x624130
			}
		} // 0x65D460
	} // 0x624130
	if (connected) {
		return 1;
	}
	Close_Waiting();
	if (!failed) {
		Show_Login_Error();
	}
	AwaitingConnection = true;
	return answer;
}

// ---- Wave 25b: out-of-line pieces of the log-in no caller reaches.

// The chosen server connected to: ServerIndex from 1 (the first server
// is never taken) to below Servers.Count; false otherwise (the byte
// cleared).
// gamemd 0x786D90 WOL::Connect_Chosen_Server() (?)
bool WOL::Connect_Chosen_Server()
{
	int const index = ServerIndex; // 0xB76468
	if (index < 1 || index >= Servers.Count) { // 0xB778D8
		return false;
	}
	return Connect_Server(Servers.Items[index]); // 0xB778E0, 0xF8 bytes each; a tail jump to 0x7864C0
}

// The stored nick (GetNick, slots 1 to 32) equal to `nick` ignoring case
// taken as the nick with its password, not mangled: true. The password is
// released first and the nick when none matches (Take_Stored_Nick, in
// line in the log-in dialog, releases neither). Modelling: the
// executable's pointers start as whatever its stack slots held; nothing
// reads them before GetNick answers 0.
// gamemd 0x786DC0 WOL::Take_Stored_Login(Wstring const &) (?)
bool WOL::Take_Stored_Login(Wstring const & nick)
{
	InitialValues::g_b7778c.ReleaseBuffer(); // 0xB7778C; 0x7B5340
	char * stored = nullptr;
	char * storedPassword = nullptr;
	for (int slot = 1; slot <= 32; ++slot) {
		if (Chat->GetNick(slot, &stored, &storedPassword) == 0 && stored != nullptr && std::strlen(stored) != 0
			&& Game_stricmp(nick.PeekBuffer(), stored) == 0) { // 0xAC116C +0x90; 0x7B5440; 0x7C8D20
			InitialValues::g_b73e40 = stored;         // 0x7B48D0
			InitialValues::g_b7778c = storedPassword;
			MangleNick = 0;                           // 0x84A238
			return true;
		}
	}
	InitialValues::g_b73e40.ReleaseBuffer(); // 0xB73E40
	return false;
}
