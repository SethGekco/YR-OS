// The new nick from the log-in dialog (wol/newnick.h), wave 24w (WOL
// pass, fork L1).

#include "platform/systemcall.h"
#include "wol/newnick.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/shell.h"
#include "wol/waitdialog.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

int WOL::NewNickMonth = 0;      // 0xB73A1C
int WOL::NewNickDay = 0;        // 0xB73AB8
int WOL::NewNickYear = 0;       // 0xB7782C
int WOL::NewNickNewsletter = 0; // 0xB76228
int WOL::NewNickShareInfo = 0;  // 0xB76C20
int WOL::NewNickResult = 0;     // 0xB77DF0
int WOL::RegistrationTabs = 0;  // 0xB77E90

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

WideChar const * Wonline(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, WonlineFile, line); // 0x734E60
}

// A message in NetShare's box (0x5E2CD0, the online pump 0x77D710): its
// answer.
int Show_Box(char const * label, int line, int kind = 0)
{
	return NetShare::Message_Box(Wonline(label, line), kind, &WOL::Service_Pump, false);
}

// The update check's account names (0x84B7AC, 0x84B7B4).
char TibSun[] = "TibSun";
char TibPass[] = "TibPass99";

// The months in the form's combo box, in order (TXT_JANUARY 0x84A0C4 to
// TXT_DECEMBER 0x849FDC).
char const * const Months[12] = {"TXT_JANUARY", "TXT_FEBRUARY", "TXT_MARCH", "TXT_APRIL", "TXT_MAY", "TXT_JUNE",
	"TXT_JULY", "TXT_AUGUST", "TXT_SEPTEMBER", "TXT_OCTOBER", "TXT_NOVEMBER", "TXT_DECEMBER"};

// The waiting dialog (0xC4) closed with every awaited answer dropped and
// the top dialog's input field (0x540) focused when it has one (inline).
void Close_Waiting()
{
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0;     // 0xB77DC8
		UI::CloseDialog(waiting, 0); // 0x7757E0
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; 0x7E14A8
	if (field != nullptr) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// `text` in the form's field `id` (0x4B4), "" (0x889F64) when empty.
void Set_Field(void * form, int id, Wstring const & text)
{
	char const * const shown = text.Length() > 0 ? text.PeekBuffer() : ""; // 0x7B54B0; 0x7B5400
	Platform::Send_Message(Platform::Get_Dialog_Item(form, id), 0x4B4, 0, reinterpret_cast<std::intptr_t>(shown)); // 0x7E14A8; 0x7E14A4
}

// The number `value` in the form's field `id` when positive (a Wstring
// made with FromInteger, 0x7B6290), "" otherwise.
void Set_Number(void * form, int id, int value)
{
	if (value > 0) {
		Wstring number;
		number.FromInteger(value);
		char const * const shown = static_cast<Wstring const &>(number).PeekBuffer(); // 0x7B5400
		Platform::Send_Message(Platform::Get_Dialog_Item(form, id), 0x4B4, 0, reinterpret_cast<std::intptr_t>(shown));
	} else {
		Platform::Send_Message(Platform::Get_Dialog_Item(form, id), 0x4B4, 0, reinterpret_cast<std::intptr_t>(""));
	}
} // 0x7B46F0

// `text` copied into the stack buffer of `size` bytes, emptied first (the
// executable's strcpy in line).
void Copy_Field(char * buffer, std::size_t size, Wstring const & text)
{
	buffer[0] = 0;
	char const * const source = static_cast<Wstring const &>(text).PeekBuffer(); // 0x7B5400
	if constexpr (Fixes::Enabled) {
		// FIX NewNickFieldOverrun: the executable copies the field's text
		// without a bound, and the e-mail fields have no length limit (a
		// longer text overruns the 128-byte stack buffer); this cuts it
		// to the buffer.
		std::strncpy(buffer, source, size - 1);
		buffer[size - 1] = 0;
	} else {
		std::strcpy(buffer, source);
	}
}

// The log-in dialog back (SW_SHOW) with its control image dropped.
void Show_Login(void * dialog)
{
	Platform::Show_Window(dialog, 5);         // 0x7E1498
	OwnerDraw::SetNeedsControlImage(dialog, 0); // 0x60F760
}

// The field `id`'s text into `text` (emptied first; left empty without
// the field): whether the field is there.
bool Read_Field(void * dialog, int id, Wstring & text)
{
	text.ReleaseBuffer(); // 0x7B5340
	void * const field = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
	if (field == nullptr) {
		return false;
	}
	OwnerDraw::Get_Window_Text(field, &text); // 0x623E40
	return true;
}

} // namespace

// gamemd 0x788B00 WOL::New_Nick(HWND) (?)
void WOL::New_Nick(void * dialog)
{
	OwnerDraw::DrawCampaignMenuTransition(dialog, false); // 0x6071E0
	Draw_Dialog_Frame(nullptr, true);                    // 0x52FEC0
	int month = 1;      // [esp+0x2C]: from 1
	int newsletter = 1; // [esp+0x1C]
	int day = 0;        // [esp+0x34]
	int year = 0;       // [esp+0x18]
	for (void * const event : Events) { // 0xB73684 to 0xB736CC
		Reset_Event(event); // 0x7E1178
	}
	char nick[0x20] = {};         // [esp+0x7C]
	char password[0x20] = {};     // [esp+0x3C]
	char repeat[0x20] = {};       // [esp+0x5C]
	char email[0x80] = {};        // [esp+0x9C]
	char parentEmail[0x80] = {};  // [esp+0x11C]
	Show_Wait_Message(0x80, WideWstring(Wonline("WOL:NewAccountFetch", 0x2A4A)), false); // 0x84B7D8; 0x792BE0
	Debug::Log("Newnick update check\n"); // 0x84B7C0; 0x4068E0
	Chat->RequestServerList(ProductSKU, 0x10001, TibSun, TibPass, 0x23); // 0xAC116C +0x10; 0x84A234
	unsigned result = 0;
	do {
		result = Wait_Events(Events, 18, 100); // 0x7E113C
		while (result == 0x102) {
			Pump(); // 0x77F900
			result = Wait_Events(Events, 18, 100);
		}
		// Modelling: an answer past the events (WAIT_FAILED) resets the
		// word the executable reads after the array (and waits again,
		// for ever), never one of the events (null here: nothing).
		Reset_Event(result < 18 ? Events[result] : nullptr);
	} while (result != 0 && result != 1);
	Close_Waiting();
	if (result == 0) {
		Show_Login(dialog);
		return;
	}
	if (result == 8) { // never: the wait above ends only at 0 or 1 (kept)
		Platform::Set_Event(Events[8]); // 0xB736A4; 0x7E1234
		Show_Login(dialog);
		return;
	}
	for (;;) { // 0x788CD6: the new-nick form
		OwnerDraw::LoadNewNickArt();      // 0x72C240
		Draw_Dialog_Frame(nullptr, true);
		void * const form = UI::OpenDialog(Game::hInstance, 0xE7, Game::hWnd, &New_Nick_Proc, false); // 0xB732F0, 0xB73550; 0x775700
		UI::RegisterWindow(form, 0xE7); // 0x622820
		Platform::Send_Dialog_Item_Message(form, 0x62E, 0x14E, static_cast<std::uintptr_t>(month - 1), 0); // 0x7E1490; CB_SETCURSEL
		Set_Number(form, 0x62F, day);
		Set_Number(form, 0x630, year);
		Platform::Send_Dialog_Item_Message(form, 0x626, 0x4B4, 0, reinterpret_cast<std::intptr_t>(email));
		Platform::Send_Dialog_Item_Message(form, 0x631, 0xF1, static_cast<std::uintptr_t>(newsletter), 0); // BM_SETCHECK
		Platform::Show_Window(dialog, 0); // SW_HIDE
		Platform::Show_Window(form, 1);
		if (Run_Modal_Dialog(form, &Service_Pump, 0, true, true) != 1) { // 0x7759E0; 0x77D710
			Platform::Show_Window(dialog, 1);
			Show_Login(dialog);
			OwnerDraw::UnloadNewNickArt(); // 0x72C290
			return;
		}
		Copy_Field(email, sizeof email, InitialValues::g_b76e34); // 0xB76E34
		year = NewNickYear;             // 0xB7782C
		day = NewNickDay;               // 0xB73AB8
		month = NewNickMonth + 1;       // 0xB73A1C
		newsletter = NewNickNewsletter; // 0xB76228
		if (month <= 0) {
			Show_Box("TXT_INVALID_MONTH", 0x2AAA); // 0x84B6A4
			continue;
		}
		if (day <= 0 || year <= 0 || std::strlen(email) < 6) {
			// Quirk kept: a month of 12 (December) is called invalid here.
			if (month >= 12) {
				Show_Box("TXT_INVALID_MONTH", 0x2AAA);
			} else if (day <= 0 || day > 31) {
				Show_Box("TXT_INVALID_DAY", 0x2AAC); // 0x84B6B8
			} else if (year <= 0) {
				Show_Box("TXT_INVALID_YEAR", 0x2AAE); // 0x84B6F0
			} else if (std::strlen(email) < 6) {
				Show_Box("TXT_INVALID_EMAIL", 0x2AB0); // 0x84B6DC
			} else { // never: one of the three tests above held (kept)
				Show_Box("TXT_REQUIRED_FIELD", 0x2AB2); // 0x84B6C8
			}
			continue;
		}
		AgeCheckConsent = 0; // 0xB77E64
		AgeCheckYears = -1;  // 0xB77E60
		if (NetUtil->RequestAgeCheck(month, day, year, email) != 0) { // 0xAC1170 +0x28
			Show_Box("TXT_CANT_CONNECT", 0x2ABB); // 0x84A5BC
		} else {
			Show_Wait_Message(0x100, WideWstring(Wonline("WOL:RequestingNickname", 0x2ABE)), true); // 0x84B794
			if (AgeCheckYears < 0) {
				if (AgeCheckResult == static_cast<int>(0x80040100u)) { // 0xB77DF4
					Show_Box("TXT_REQUIRED_FIELD", 0x2AC2);
				} else {
					Show_Box("TXT_CANT_CONNECT", 0x2AC4);
				}
				continue;
			}
			if (AgeCheckYears < 13 && AgeCheckConsent == 0) {
				if (Show_Box("TXT_CONSENT_REQUIRED", 0x2ACD, 4) == 6) { // 0x84B77C; yes
					char url[0xF0]; // [esp+0x19C]
					std::snprintf(url, sizeof url, "http://apiregister.westwood.com/consent_form/index_%d.html",
						static_cast<int>(SKUByte)); // 0x84B740; 0xB77E50; 0x7C8EF4 (it fits)
					Launch_Browser(url, true); // 0x77DC90
				}
				continue;
			}
		}
		for (;;) { // 0x788F12: the registration form
			OwnerDraw::LoadRegistrationArt(); // 0x72C420
			int const kind = AgeCheckYears < 13 ? 0xE6 : (AgeCheckYears >= 18 ? 0xF4 : 0xF3); // [esp+0x10]
			void * const form = UI::OpenDialog(Game::hInstance, kind, Game::hWnd, &Registration_Proc, false);
			UI::RegisterWindow(form, kind);
			Set_Field(form, 0x628, InitialValues::g_b77794); // the nick
			Set_Field(form, 0x5E5, InitialValues::g_b765ec); // the parent's e-mail
			Set_Field(form, 0x72C, InitialValues::g_b778f4); // the password
			Set_Field(form, 0x627, InitialValues::g_b778fc); // its repeat
			Platform::Show_Window(form, 1);
			Platform::Send_Message(form, 0x4A9, 0, 1);
			// Cancelled: the new-nick form again, the registration art
			// left loaded (kept).
			if (Run_Modal_Dialog(form, &Service_Pump, 0, true, true) != 1) {
				break;
			}
			Copy_Field(nick, sizeof nick, InitialValues::g_b77794);
			Copy_Field(password, sizeof password, InitialValues::g_b778f4);
			Copy_Field(repeat, sizeof repeat, InitialValues::g_b778fc);
			parentEmail[0] = 0;
			if (kind == 0xF3) {
				Copy_Field(parentEmail, sizeof parentEmail, InitialValues::g_b765ec);
			}
			int shareInfo = 0; // [esp+0x30]
			if (kind == 0xF4) {
				shareInfo = NewNickShareInfo; // 0xB76C20
			}
			if (std::strcmp(password, repeat) != 0) { // in line
				Show_Box("TXT_PASSWORD_VERIFY", 0x2B41); // 0x84B72C
				continue;
			}
			if (std::strlen(password) != 8) {
				Show_Box("TXT_PASSWORD_TOO_SHORT", 0x2B46); // 0x84B714
				continue;
			}
			if (NetUtil->RequestNewNick(nick, password, email, parentEmail, newsletter, shareInfo) != 0) { // +0x24
				Show_Box("TXT_CANT_CONNECT", 0x2B4B);
			} else {
				Show_Wait_Message(0x100, WideWstring(Wonline("TXT_REQ_NICK", 0x2B4D)), true); // 0x84B704
				if (NewNickResult < 0) { // 0xB77DF0
					continue;
				}
			}
			Show_Login(dialog);
			OwnerDraw::UnloadRegistrationArt(); // 0x72C470
			return;
		}
	}
}

// The new-nick form's procedure, read from the disassembly (in the ledger
// since wave 25b).
// gamemd 0x78E230 WOL::New_Nick_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::New_Nick_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: { // OK
			Read_Field(dialog, 0x626, InitialValues::g_b76e34); // the e-mail
			InitialValues::g_b73b30.ReleaseBuffer();
			void * const combo = Platform::Get_Dialog_Item(dialog, 0x62E);
			if (combo == nullptr) {
				NewNickMonth = 0;
			} else {
				OwnerDraw::Get_Window_Text(combo, &InitialValues::g_b73b30);
				char const * const chosen = static_cast<Wstring const &>(InitialValues::g_b73b30).PeekBuffer(); // 0x7B5400
				// The month whose name (made narrow, 0x7350C0) matches
				// ignoring case (0x7C8D20); none leaves NewNickMonth.
				for (int i = 0; i < 12; ++i) {
					char const * const name = WideToCharRing(Wonline(Months[i], 0x3ADF + 2 * i));
					if (Game_stricmp(chosen, name) == 0) {
						NewNickMonth = i;
						break;
					}
				}
			}
			if (Read_Field(dialog, 0x62F, InitialValues::g_b7622c)) {
				NewNickDay = static_cast<int>(std::atol(static_cast<Wstring const &>(InitialValues::g_b7622c).PeekBuffer())); // 0x7C9B72
			}
			if (Read_Field(dialog, 0x630, InitialValues::g_b76908)) {
				NewNickYear = static_cast<int>(std::atol(static_cast<Wstring const &>(InitialValues::g_b76908).PeekBuffer()));
			}
			NewNickNewsletter = 0;
			if (void * const check = Platform::Get_Dialog_Item(dialog, 0x631)) {
				NewNickNewsletter = static_cast<int>(Platform::Send_Message(check, 0xF0, 0, 0)); // BM_GETCHECK
			}
			UI::CloseDialog(dialog, 1); // 0x7757E0
			return 0;
		}
		case 2: // Cancel
			UI::CloseDialog(dialog, 2);
			return 0;
		case 0x576: // the privacy policy
			Launch_Browser("http://privacypolicy.westwood.com", false); // 0x84BA1C; 0x77DC90
			return 0;
		default:
			return 0;
		}
	case 0x497: { // set up
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x626), 0x4D1, 1, 0); // 0x7E14A8; 0x7E14A4
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x62F), 0xC5, 2, 0);  // EM_LIMITTEXT
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x630), 0xC5, 4, 0);
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x62F)); // 0x7E13CC
		void * const combo = Platform::Get_Dialog_Item(dialog, 0x62E);
		UI::ClearComboBox(combo); // 0x623840
		for (int i = 0; i < 12; ++i) {
			Platform::Send_Message(combo, 0x4C2, 0, reinterpret_cast<std::intptr_t>(Wonline(Months[i], 0x3B3A + i)));
		}
		Platform::Send_Dialog_Item_Message(dialog, 0x62E, 0x14E, 0, 0); // 0x7E1490; CB_SETCURSEL
		Platform::Send_Message(dialog, 0x4A9, 0, 1);
		return 0;
	}
	case 0x4DB: // the focus passed on
		OwnerDraw::Focus_Next_Tab_Item(reinterpret_cast<void *>(lParam), wParam != 0); // 0x600C70
		return 0;
	default:
		return 0;
	}
}

// The registration forms' procedure, read from the disassembly (in the
// ledger since wave 25b).
// gamemd 0x78E950 WOL::Registration_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WOL::Registration_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x111: // WM_COMMAND
		switch (wParam & 0xFFFF) {
		case 1: { // OK
			int const kind = OwnerDraw::GetDialogID(dialog); // 0x60D320
			Read_Field(dialog, 0x628, InitialValues::g_b77794); // the nick
			Read_Field(dialog, 0x72C, InitialValues::g_b778f4); // the password
			Read_Field(dialog, 0x627, InitialValues::g_b778fc); // its repeat
			if (kind == 0xF3) {
				Read_Field(dialog, 0x5E5, InitialValues::g_b765ec); // the parent's e-mail
			} else if (kind == 0xF4) {
				NewNickShareInfo = 0;
				if (void * const check = Platform::Get_Dialog_Item(dialog, 0x66B)) {
					NewNickShareInfo = static_cast<int>(Platform::Send_Message(check, 0xF0, 0, 0)); // BM_GETCHECK
				}
			}
			UI::CloseDialog(dialog, 1); // 0x7757E0
			return 0;
		}
		case 2: // Cancel
			UI::CloseDialog(dialog, 2);
			return 0;
		default:
			return 0;
		}
	case 0x497: // set up
		for (int const id : {0x628, 0x72C, 0x627, 0x5E5}) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4D1, 1, 0); // 0x7E14A8; 0x7E14A4
		}
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x628), 0xC5, 9, 0); // EM_LIMITTEXT
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x72C), 0xC5, 8, 0);
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x627), 0xC5, 8, 0);
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x628)); // 0x7E13CC
		return 0;
	case 0x4DB: // the focus passed on
		++RegistrationTabs; // 0xB77E90
		OwnerDraw::Focus_Next_Tab_Item(reinterpret_cast<void *>(lParam), wParam != 0); // 0x600C70
		return 0;
	default:
		return 0;
	}
}
