// The phone book entry editor (wave 24d, dialogs; ui/phoneentrydialog.h).
#include "platform/systemcall.h"
#include "ui/phoneentrydialog.h"

#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "text/strtrim.h"
#include "ui/serialsettingsdialog.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cstring>

namespace {

// The entry's name: wide text of 21 units at +0x70.
WideChar * Name_Of(PhoneEntryType * entry)
{
	return entry->Name;
}

// wcslen (0x7CA405).
std::size_t Wide_Length(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// _wcsupr (0x7DDCD6): the C locale's fast path, a to z only.
void Wide_Upper(WideChar * text)
{
	for (WideChar * c = text; *c != 0; ++c) {
		if (*c >= u'a' && *c <= u'z') {
			*c = static_cast<WideChar>(*c - 0x20);
		}
	}
}

} // namespace

// gamemd 0x6316E0 PhoneEntryDialog::Run(PhoneEntryType *) (?)
bool PhoneEntryDialog::Run(PhoneEntryType * entry)
{
	if (entry == nullptr) {
		return false;
	}
	Window = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xEF)), &Dialog_Proc, 0); // 0x622650
	if (Window != nullptr) {
		Entry = entry;
		Result = -1;
		Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(this)); // DWL_USER; 0x7E1470
		Set_Controls();
		UI::FocusOnWindow(Window); // 0x622800
		while (Result < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(Window); // 0x622720
	}
	return Result == 1;
}

// gamemd 0x6319C0 PhoneEntryDialog::Read_Controls() (?)
void PhoneEntryDialog::Read_Controls()
{
	WideChar * const name = Name_Of(Entry);
	if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5)) { // 0x7E14A8
		Platform::Send_Message(edit, 0x4B3, 0x15, reinterpret_cast<std::intptr_t>(name)); // 0x7E14A4
		if (Wide_Length(name) != 0) {
			Wide_Upper(name);
		} else {
			WideChar const * const none = StringTable::LoadString("TXT_NONAME", nullptr, "D:\\ra2mdpost\\PhoneEd.cpp", 0x2F5); // 0x83676C, 0x836778; 0x734E60
			std::size_t n = 0;
			if constexpr (Fixes::Enabled) {
				// FIX phone-entry-noname-bound: the executable copies the
				// text unbounded (wcscpy 0x7CA489) into the 21 units of the
				// name; this copies at most 20 and the terminator.
				while (n + 1 < sizeof Entry->Name / sizeof(WideChar) && none[n] != 0) {
					name[n] = none[n];
					++n;
				}
				name[n] = 0;
			} else {
				do {
					name[n] = none[n];
				} while (none[n++] != 0);
			}
		}
	}
	Debug::Log("Name: %ls\n", name); // 0x82C550; 0x4068E0
	if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5DF)) {
		Platform::Send_Message(edit, 0x4B5, 0x15, reinterpret_cast<std::intptr_t>(Entry->Number));
	}
	Debug::Log("Number: %s\n", Entry->Number); // 0x8367BC
	void * const custom = Platform::Get_Dialog_Item(Window, 0x664);
	if (custom != nullptr && Platform::Send_Message(custom, 0xF0, 0, 0) == 1) { // BM_GETCHECK
		Entry->Settings = Settings; // rep movsd of 0x1C words
	} else {
		SerialSettingsType & settings = Entry->Settings;
		settings.Port = 0;
		settings.IRQ = -1;
		settings.Baud = -1;
		settings.DialMethod = 0;
		settings.InitStringIndex = -1;
		settings.CallWaitStringIndex = 3;
		settings.CallWaitString[0] = '\0';
	}
	Debug::Log("Settings: Port %d, Baud %d\n", Entry->Settings.Port, Entry->Settings.Baud); // 0x8367A0
}

// gamemd 0x631B20 PhoneEntryDialog::Set_Controls() (?)
void PhoneEntryDialog::Set_Controls()
{
	Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5E5), 0x4B2, 0, reinterpret_cast<std::intptr_t>(Name_Of(Entry)));
	Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5DF), 0x4B4, 0, reinterpret_cast<std::intptr_t>(Entry->Number));
	SerialSettingsType const & settings = Entry->Settings;
	bool custom = false;
	if (settings.Port == 0 || settings.IRQ == -1 || settings.Baud == -1) {
		Settings = SessionClass::Instance.SerialDefaults; // 0xA8DAC0
	} else {
		Settings = settings;
		custom = true;
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x664)) {
		Platform::Send_Message(button, 0xF1, custom ? 1 : 0, 0); // BM_SETCHECK
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x663)) {
		Platform::Send_Message(button, 0xF1, custom ? 0 : 1, 0);
	}
}

// gamemd 0x631760 PhoneEntryDialog::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK PhoneEntryDialog::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const standard = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (standard != 0) {
		return standard;
	}
	auto * const self = reinterpret_cast<PhoneEntryDialog *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	if (message == 0x497) {
		Platform::Send_Dialog_Item_Message(dialog, 0x5E5, 0xC5, 0x14, 0); // EM_LIMITTEXT 20; 0x7E1490
		Platform::Send_Dialog_Item_Message(dialog, 0x5DF, 0xC5, 0x14, 0);
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const code = static_cast<unsigned>(wParam >> 16);
	void * const control = reinterpret_cast<void *>(lParam);
	switch (id) {
	case 0x5DF: // the number, trimmed
		if (code == 0x501 || code == 0x200) {
			char number[0x40];
			Platform::Send_Message(control, 0x4B5, 0x40, reinterpret_cast<std::intptr_t>(number));
			strtrim(number); // 0x727CF0
			Platform::Send_Message(control, 0x4B4, 0, reinterpret_cast<std::intptr_t>(number));
		}
		return 0;

	case 0x5E5: // the name, trimmed
		if (code == 0x501 || code == 0x200) {
			WideChar name[0x40];
			Platform::Send_Message(control, 0x4B3, 0x40, reinterpret_cast<std::intptr_t>(name));
			wcstrim(name); // 0x727D60
			Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
		}
		return 0;

	case 1: // OK (IDOK; the executable compares 1, not 0x5E4)
		if (code == 0) {
			self->Read_Controls(); // 0x6319C0
			self->Result = 1;
		}
		return 0;

	case 2: // cancel (IDCANCEL, not 0x5E3)
		if (code == 0) {
			self->Result = 2;
		}
		return 0;

	case 0x663: // the defaults
		if (code != 0) {
			Platform::Send_Message(control, 0xF1, 1, 0); // BM_SETCHECK
			Platform::Send_Dialog_Item_Message(dialog, 0x664, 0xF1, 0, 0);
		}
		return 0;

	case 0x664: { // custom settings: the serial settings editor on Settings
		if (code == 0) {
			return 0;
		}
		Platform::Send_Message(control, 0xF1, 1, 0);
		Platform::Send_Dialog_Item_Message(dialog, 0x663, 0xF1, 0, 0);
		Platform::Update_Window(dialog);     // 0x7E146C
		Platform::Show_Window(dialog, 0);    // SW_HIDE; 0x7E1498
		Platform::Update_Window(Game::hWnd); // 0xB73550
		SerialSettingsDialog editor; // on the stack, not constructed
		editor.Run(&self->Settings); // 0x6956D0, the answer dropped
		Platform::Show_Window(dialog, 5); // SW_SHOW
		return 0;
	}

	default:
		return 0;
	}
}
