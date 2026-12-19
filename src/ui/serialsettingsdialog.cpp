// The serial settings editor (wave 24d, dialogs; serialsettingsdialog.h).

#include "platform/systemcall.h"
#include "ui/serialsettingsdialog.h"

#include "ipx/nullmodemclass.h"
#include "lobby/modemregistry.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "text/stricmp.h"
#include "text/strtrim.h"
#include "ui/combodata.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\SerialEd.cpp"; // 0x83EC28

// The baud combo's texts (0x83EB58), the item data 0 to 5.
WideChar const * const BaudTexts[6] = {u"14400", u"19200", u"28800", u"38400", u"57600", u"115200"};

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Platform::Send_Message(window, message, wParam, lParam); // SendMessageA 0x7E14A4
}

std::intptr_t Send_Text(void * window, unsigned message, std::uintptr_t wParam, void const * text)
{
	return Send(window, message, wParam, reinterpret_cast<std::intptr_t>(text));
}

// The capacity the port combo's texts are written with: the executable's
// copies into its 0x80-unit stack buffers are unbounded.
std::size_t Text_Capacity(std::size_t units)
{
	if constexpr (Fixes::Enabled) {
		// FIX serial-text-bound: the executable's wcscpy (0x7CA489) and
		// swprintf (0x7CA564) into the port combo's two 0x80-unit buffers
		// are unbounded (a long TXT_CUSTOM or modem name runs past them on
		// the stack); this cuts the text at the buffer's end.
		return units;
	} else {
		return static_cast<std::size_t>(-1);
	}
}

// swprintf (0x7CA564) into a buffer of `units`.
void Format(WideChar * out, std::size_t units, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, Text_Capacity(units), format, args);
	va_end(args);
}

// wcscpy (0x7CA489) into a buffer of `units`.
void Copy(WideChar * out, std::size_t units, WideChar const * text)
{
	std::size_t const capacity = Text_Capacity(units);
	std::size_t n = 0;
	for (; n + 1 < capacity && text[n] != 0; ++n) {
		out[n] = text[n];
	}
	out[n] = 0;
}

// swscanf(text, "%d", value) (0x7CBBDB, the format 0x81B3D0): white space,
// a sign and decimal digits; `value` is left as it was without a digit.
void Scan_Int(WideChar const * text, int * value)
{
	while (*text == u' ' || (*text >= u'\t' && *text <= u'\r')) {
		++text;
	}
	bool negative = false;
	if (*text == u'-' || *text == u'+') {
		negative = *text == u'-';
		++text;
	}
	if (*text < u'0' || *text > u'9') {
		return;
	}
	unsigned number = 0;
	for (; *text >= u'0' && *text <= u'9'; ++text) {
		number = number * 10 + static_cast<unsigned>(*text - u'0');
	}
	*value = static_cast<int>(negative ? 0u - number : number);
}

// A box with the caption " " (0x82083C) and the one button TXT_OK, loaded
// first, both at `line`.
void Box(char const * name, int line)
{
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, SourceFile, line); // 0x825FB0; 0x734E60
	WideChar const * const text = StringTable::LoadString(name, nullptr, SourceFile, line);
	WWMessageBox box(u" ");
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// The custom edit `edit` of the combo item read into `text`: shown,
// enabled, given the text after the first '-' (trimmed) or "" (0x889F64)
// and focused. Nothing without the edit.
void Show_Custom_Edit(void * edit, char * text)
{
	if (edit == nullptr) {
		return;
	}
	Platform::Show_Window(edit, 5);   // SW_SHOW; 0x7E1498
	Platform::Enable_Window(edit, 1); // 0x7E14A0
	char * dash = std::strchr(text, '-'); // 0x7CAF30
	char const * value = "";
	if (dash != nullptr) {
		++dash;
		strtrim(dash); // 0x727CF0
		value = dash;
	}
	Send_Text(edit, 0x4B4, 0, value);
	Platform::Set_Focus(edit); // 0x7E13CC
}

} // namespace

// gamemd 0x6956D0 SerialSettingsDialog::Run(SerialSettingsType *) (?)
bool SerialSettingsDialog::Run(SerialSettingsType * settings)
{
	Result = -1; // +0x04
	Window = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xED)), &Dialog_Proc, 0); // 0x622650
	if (Window != nullptr) {
		Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(this)); // DWL_USER; 0x7E1470
		Set_Controls(settings); // 0x695FD0
		UI::FocusOnWindow(Window); // 0x622800
		while (Result < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(Window); // 0x622720
		if (Result == 1) {
			*settings = Settings; // +0x88, rep movsd of 0x1C words
		}
	}
	return Result == 1;
}

// gamemd 0x695760 SerialSettingsDialog::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// Read from the disassembly; its jump table (0x695B9C) follows it.
std::intptr_t OPENYR_CALLBACK SerialSettingsDialog::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const standard = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (standard != 0) {
		return standard;
	}
	auto * const self = reinterpret_cast<SerialSettingsDialog *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	if (message == 0x497) {
		if (void * const edit = Platform::Get_Dialog_Item(dialog, 0x65D)) { // 0x7E14A8
			Send(edit, 0xC5, 0x28, 0); // EM_LIMITTEXT
		}
		if (void * const edit = Platform::Get_Dialog_Item(dialog, 0x65F)) {
			Send(edit, 0xC5, 0x3E, 0);
		}
		if (void * const edit = Platform::Get_Dialog_Item(dialog, 0x65A)) {
			Send(edit, 0xC5, 0xF, 0);
		}
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const code = static_cast<unsigned>((wParam >> 16) & 0xFFFF);
	void * const control = reinterpret_cast<void *>(lParam);
	switch (id) {
	case 1: // OK
		if (code == 0 && self->Read_Controls()) { // 0x695BC0
			self->Result = 1;
		}
		return 0;

	case 2: // cancel
		if (code == 0) {
			self->Result = 2;
		}
		return 0;

	case 0x3EA: // error correction
	case 0x3EB: // compression
		if (code != 0) {
			Send(control, 0xF1, 1, 0); // BM_SETCHECK
		}
		return 0;

	case 0x65B: // pulse
		if (code != 0) {
			Send(control, 0xF1, 1, 0);
			Platform::Send_Dialog_Item_Message(dialog, 0x65C, 0xF1, 0, 0); // 0x7E1490
		}
		return 0;

	case 0x65C: // tone
		if (code != 0) {
			Send(control, 0xF1, 1, 0);
			Platform::Send_Dialog_Item_Message(dialog, 0x65B, 0xF1, 0, 0);
		}
		return 0;

	case 0x657:   // the port combo
	case 0x659: { // the call waiting combo
		if (code != 1) { // CBN_SELCHANGE
			return 0;
		}
		std::intptr_t const selection = Send(control, 0x147, 0, 0); // CB_GETCURSEL
		std::intptr_t const data = Send(control, 0x150, static_cast<std::uintptr_t>(selection), 0); // CB_GETITEMDATA
		if (data != (id == 0x657 ? 4 : 3)) {
			Platform::Set_Focus(nullptr); // 0x7E13CC
			return 0;
		}
		Send_Text(control, 0x4BD, static_cast<std::uintptr_t>(selection), self->Text); // +0x08
		::Show_Custom_Edit(Platform::Get_Dialog_Item(self->Window, id == 0x657 ? 0x65F : 0x65A), self->Text);
		return 0;
	}

	case 0x65A: { // the call waiting edit left
		if (code != 0x501 && code != 0x200) { // 0x200 EN_KILLFOCUS
			return 0;
		}
		void * const edit = Platform::Get_Dialog_Item(self->Window, 0x65A);
		if (edit == nullptr) {
			return 0;
		}
		Platform::Show_Window(edit, 0); // SW_HIDE
		Platform::Enable_Window(edit, 0);
		char * const text = self->Text;
		Send_Text(edit, 0x4B5, 0x10, text);
		text[0xF] = '\0'; // +0x17
		strtrim(text); // 0x727CF0
		for (char * c = text; *c != '\0'; ++c) { // _strupr (0x7DCFC4), the C locale's ASCII path
			if (*c >= 'a' && *c <= 'z') {
				*c = static_cast<char>(*c - 'a' + 'A');
			}
		}
		self->Set_Custom_Item(0x659, 3, text); // 0x6969C0
		return 0;
	}

	case 0x65D: // the init string edit
		if (code == 0x501) {
			self->Add_Init_String(); // 0x696AE0
		}
		return 0;

	case 0x65E: { // the init string list (LBN_DBLCLK)
		if (code != 2) {
			return 0;
		}
		if (Send(control, 0x18B, 0, 0) <= 0) { // LB_GETCOUNT
			return 0;
		}
		std::intptr_t const selection = Send(control, 0x188, 0, 0); // LB_GETCURSEL
		if (selection == -1) {
			return 0;
		}
		Send_Text(control, 0x4B7, static_cast<std::uintptr_t>(selection), self->Text);
		if (void * const edit = Platform::Get_Dialog_Item(dialog, 0x65D)) {
			Send_Text(edit, 0x4B4, 0, self->Text);
			Platform::Set_Focus(edit);
		}
		return 0;
	}

	case 0x65F: // the custom port edit left
		if (code == 0x501 || code == 0x200) {
			self->Custom_Port_Edited(); // 0x6967B0
		}
		return 0;

	case 0x660: // remove
		if (code == 0) {
			self->Remove_Init_String(); // 0x696C40
		}
		return 0;

	case 0x661: // add
		if (code == 0) {
			self->Add_Init_String(); // 0x696AE0
		}
		return 0;

	default:
		return 0;
	}
}

// gamemd 0x695BC0 SerialSettingsDialog::Read_Controls() (?)
bool SerialSettingsDialog::Read_Controls()
{
	// "Reading serial settings dialog\n" (0x4068E0, compiled out).
	SessionClass & session = SessionClass::Instance;
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x657)) {
		std::intptr_t const selection = Send(combo, 0x147, 0, 0); // CB_GETCURSEL
		std::intptr_t const data = Send(combo, 0x150, static_cast<std::uintptr_t>(selection), 0); // CB_GETITEMDATA
		Settings.Port = 1;             // +0x88
		Settings.ModemName[0] = '\0'; // +0xB8
		switch (static_cast<std::uint32_t>(data)) { // the table 0x695FB4; above 4 the default
		case 0:
			Settings.Port = 0x3F8;
			break;
		case 1:
			Settings.Port = 0x2F8;
			break;
		case 2:
			Settings.Port = 0x3E8;
			break;
		case 3:
			Settings.Port = 0x2E8;
			break;
		case 4: { // custom: the modem named after the item's '-'
			Send_Text(combo, 0x4BD, static_cast<std::uintptr_t>(selection), Text); // +0x08
			Text[0x3E] = '\0'; // +0x46
			if (char const * const dash = std::strchr(Text, '-')) { // 0x7CAF30
				std::strcpy(Settings.ModemName, dash + 1); // in line
			}
			break;
		}
		default: // a modem (or none selected): the item's text
			Send_Text(combo, 0x4BD, static_cast<std::uintptr_t>(selection), Text);
			Text[0x3E] = '\0';
			std::strcpy(Settings.ModemName, Text);
			break;
		}
	}
	// "Port: %lx\n", "Modem: %s\n" (compiled out).
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x658)) {
		std::intptr_t const selection = Send(combo, 0x147, 0, 0);
		std::intptr_t const data = Send(combo, 0x150, static_cast<std::uintptr_t>(selection), 0);
		// The texts by the item data, unchecked (0x83EB58).
		if (data == -1) {
			// Modelling: the word before the table (0x83EB54) points at
			// "TXT_CUSTOM", which read as wide text holds no number: the
			// rate is left as it is.
		} else {
			bool inside = true;
			if constexpr (Fixes::Enabled) {
				// FIX serial-baud-index: the executable reads its pointer
				// past the six texts for any other data outside 0 to 5 (a
				// fault); this leaves the rate as it is.
				inside = data >= 0 && data < 6;
			}
			if (inside) {
				Scan_Int(BaudTexts[data], &Settings.Baud); // swscanf 0x7CBBDB; +0x90
			}
		}
	}
	// "Baud: %ld\n" (compiled out).
	if (void * const list = Platform::Get_Dialog_Item(Window, 0x65E)) {
		std::intptr_t const selection = Send(list, 0x188, 0, 0); // LB_GETCURSEL
		if (selection == -1 || session.InitStrings.Count == 0) { // 0xA8DB5C
			Settings.InitStringIndex = -1; // +0x98
		} else {
			Settings.InitStringIndex = static_cast<int>(selection);
		}
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x659)) {
		std::intptr_t const selection = Send(combo, 0x147, 0, 0);
		std::intptr_t const data = Send(combo, 0x150, static_cast<std::uintptr_t>(selection), 0);
		Settings.CallWaitStringIndex = static_cast<int>(data); // +0x9C
		Settings.CallWaitString[0] = '\0';                       // +0xA8
		if (data == 3) {
			Send_Text(combo, 0x4BD, static_cast<std::uintptr_t>(selection), Text);
			Text[0xF] = '\0'; // +0x17
			if (char const * const dash = std::strchr(Text, '-')) {
				std::strcpy(Settings.CallWaitString, dash + 1);
			}
		}
	}
	Settings.DialMethod = 0; // +0x94
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x65B)) {
		if (Send(button, 0xF0, 0, 0) == 1) { // BM_GETCHECK
			Settings.DialMethod = 1;
		}
	}
	// "DialMethod: %s\n" with "Pulse" or "Tone" (compiled out).
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x3EA)) {
		Settings.ErrorCorrection = Send(button, 0xF0, 0, 0) == 1 ? 1 : 0; // +0xA4
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x3EB)) {
		Settings.Compression = Send(button, 0xF0, 0, 0) == 1 ? 1 : 0; // +0xA0
	}
	int const port = NullModemClass::Instance.Detect_Port(&Settings); // 0x5F19E0 on 0xA8EA70
	if (port == 0) {
		return true;
	}
	if (port == 1) {
		Box("TXT_UNABLE_TO_OPEN_PORT", 0x213); // 0x83EBF8
	} else if (port == 2) {
		Box("TXT_IRQ_ALREADY_IN_USE", 0x217); // 0x83EC10
	}
	return false;
}

// gamemd 0x695FD0 SerialSettingsDialog::Set_Controls(SerialSettingsType const *) (?)
void SerialSettingsDialog::Set_Controls(SerialSettingsType const * settings)
{
	Settings = *settings; // +0x88, rep movsd of 0x1C words
	if (Settings.Port == 0) {
		Settings.Port = 0x2F8;
	}
	if (Settings.IRQ == -1) { // +0x8C
		Settings.IRQ = 3;
	}
	if (Settings.Baud == -1) { // +0x90
		Settings.Baud = 0xE100;
	}
	Fill_Ports(); // 0x696200
	Fill_Bauds(); // 0x6964C0
	SessionClass & session = SessionClass::Instance;
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x659)) { // 0x7E14A8
		Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		for (int i = 0; i < 4; ++i) {
			// The four texts read unchecked (0xA8DB68).
			std::intptr_t const item = Send_Text(combo, 0x4C2, 0, session.WaitTexts.Items[i]);
			Send(combo, 0x151, static_cast<std::uintptr_t>(item), i); // CB_SETITEMDATA
		}
		int const selection = ComboData::Find(combo, -1, Settings.CallWaitStringIndex); // 0x776E10; +0x9C
		Send(combo, 0x14E, static_cast<std::uintptr_t>(selection), 0); // CB_SETCURSEL
	}
	bool const tone = Settings.DialMethod == 0; // +0x94
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x65C)) {
		Send(button, 0xF1, tone ? 1 : 0, 0); // BM_SETCHECK
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x65B)) {
		Send(button, 0xF1, tone ? 0 : 1, 0);
	}
	if (session.InitStrings.Count == 0) { // 0xA8DB5C
		char * const atz = static_cast<char *>(::operator new(8)); // 0x7C8E17, the answer used unchecked
		std::strcpy(atz, "ATZ"); // 0x832A08, in line
		session.InitStrings.AddItem(atz); // in line; a full list that may not grow drops it
		Settings.InitStringIndex = 0; // +0x98
	}
	Fill_Init_Strings(); // 0x696610
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x3EB)) {
		Send(button, 0xF1, settings->Compression != 0 ? 1 : 0, 0); // the caller's settings, +0x18
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x3EA)) {
		Send(button, 0xF1, settings->ErrorCorrection != 0 ? 1 : 0, 0); // +0x1C
	}
}

// gamemd 0x696200 SerialSettingsDialog::Fill_Ports() (?)
void SerialSettingsDialog::Fill_Ports()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x657); // 0x7E14A8
	if (combo == nullptr) {
		return;
	}
	Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	static char const * const ports[4] = {"TXT_COM1", "TXT_COM2", "TXT_COM3", "TXT_COM4"}; // 0x83EB44
	for (int i = 0; i < 4; ++i) {
		WideChar const * const text = StringTable::LoadString(ports[i], nullptr, SourceFile, 0x287); // 0x734E60
		std::intptr_t const item = Send_Text(combo, 0x4C2, 0, text);
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), i); // CB_SETITEMDATA
	}
	ModemCount = 0; // +0xF8
	for (int i = 0; i < 10; ++i) {
		ModemRegistryEntry * const entry = new (std::nothrow) ModemRegistryEntry; // operator new(0x1C), 0x7C8E17
		if (entry == nullptr) {
			continue;
		}
		ModemRegistry::Construct(entry, i); // 0x5BB6E0, answering the entry
		if (entry->Name != nullptr) {
			char * const name = ModemNames[ModemCount]; // +0xFC + 0x3F each
			std::strncpy(name, entry->Name, 0x3F); // 0x7C91D0
			std::intptr_t const item = Send_Text(combo, 0x4BC, 0, name);
			Send(combo, 0x151, static_cast<std::uintptr_t>(item), ModemCount + 5);
			++ModemCount;
		}
		delete entry; // 0x5BBED0 (a jump to the destructor 0x5BBEE0), 0x7C8B3D
	}
	WideChar custom[0x80]; // the first of the two stack buffers
	Copy(custom, 0x80, StringTable::LoadString("TXT_CUSTOM", nullptr, SourceFile, 0x2A2)); // 0x83EBBC
	std::intptr_t const item = Send_Text(combo, 0x4C2, 0, custom);
	Send(combo, 0x151, static_cast<std::uintptr_t>(item), 4);
	Send(combo, 0x14E, 0, 0); // CB_SETCURSEL
	std::intptr_t selection = -1;
	char const * const modem = Settings.ModemName; // +0xB8
	if (modem[0] != '\0') {
		selection = Send_Text(combo, 0x4B8, static_cast<std::uintptr_t>(-1), modem); // the item of that text
		if (selection == -1) {
			selection = ComboData::Find(combo, -1, 4); // 0x776E10
			if (selection != -1) {
				WideChar const * const label = StringTable::LoadString("TXT_CUSTOM", nullptr, SourceFile, 0x2B4);
				Format(custom, 0x80, u"%s %hs", label, modem); // 0x83ECB4
				Send(combo, 0x144, static_cast<std::uintptr_t>(selection), 0); // CB_DELETESTRING
				selection = Send_Text(combo, 0x4C2, 0, custom);
				Send(combo, 0x151, static_cast<std::uintptr_t>(selection), 4);
			}
		}
	} else {
		int data = -1;
		switch (Settings.Port) { // +0x88
		case 0x3F8:
			data = 0;
			break;
		case 0x2F8:
			data = 1;
			break;
		case 0x3E8:
			data = 2;
			break;
		case 0x2E8:
			data = 3;
			break;
		default:
			break;
		}
		if (data >= 0) {
			selection = ComboData::Find(combo, -1, data);
		} else {
			selection = ComboData::Find(combo, -1, 4);
			if (selection != -1) {
				WideChar text[0x80]; // the second stack buffer
				WideChar const * const label = StringTable::LoadString("TXT_CUSTOM", nullptr, SourceFile, 0x2DA);
				Format(text, 0x80, u"%s %x", label, Settings.Port); // 0x83ECA8
				Send(combo, 0x144, static_cast<std::uintptr_t>(selection), 0);
				selection = Send_Text(combo, 0x4C2, 0, text);
				Send(combo, 0x151, static_cast<std::uintptr_t>(selection), 4);
			}
		}
	}
	Send(combo, 0x14E, static_cast<std::uintptr_t>(selection), 0);
}

// gamemd 0x6964C0 SerialSettingsDialog::Fill_Bauds() (?)
void SerialSettingsDialog::Fill_Bauds()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x658);
	if (combo == nullptr) {
		return;
	}
	Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	for (int i = 0; i < 6; ++i) {
		std::intptr_t const item = Send_Text(combo, 0x4C2, 0, BaudTexts[i]);
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), i);
	}
	int data = 3;
	switch (Settings.Baud) { // +0x90
	case 0x3840:
		data = 0;
		break;
	case 0x4B00:
		data = 1;
		break;
	case 0x7080:
		data = 2;
		break;
	case 0xE100:
		data = 4;
		break;
	case 0x1C200:
		data = 5;
		break;
	default:
		break;
	}
	Send(combo, 0x14E, static_cast<std::uintptr_t>(ComboData::Find(combo, -1, data)), 0); // 0x776E10; CB_SETCURSEL
}

// gamemd 0x696610 SerialSettingsDialog::Fill_Init_Strings() (?)
void SerialSettingsDialog::Fill_Init_Strings()
{
	void * const list = Platform::Get_Dialog_Item(Window, 0x65E);
	if (list == nullptr) {
		return;
	}
	Send(list, 0x184, 0, 0); // LB_RESETCONTENT
	DynamicVectorClass<char *> const & strings = SessionClass::Instance.InitStrings; // 0xA8DB4C
	for (int i = 0; i < strings.Count; ++i) { // 0xA8DB5C, read again each round
		Send_Text(list, 0x4C8, 0, strings.Items[i]); // 0xA8DB50
	}
	int & index = Settings.InitStringIndex; // +0x98
	if (Send(list, 0x18B, 0, 0) == 0 || index < -1) { // LB_GETCOUNT
		index = -1;
	} else if (index >= Send(list, 0x18B, 0, 0)) {
		index = 0;
	}
	if (index != -1) {
		Send(list, 0x186, static_cast<std::uintptr_t>(index), 0); // LB_SETCURSEL
	}
}

// The dial buttons and the edit callees of the procedure (wave 25a).

namespace {

// _strupr (0x7DCFC4), the C locale's ASCII path.
void Upper_Case(char * text)
{
	for (char * c = text; *c != '\0'; ++c) {
		if (*c >= 'a' && *c <= 'z') {
			*c = static_cast<char>(*c - 'a' + 'A');
		}
	}
}

// Appends `c` to `out` at `*at` while there is room for it and the NUL in
// `capacity` bytes.
void Put(char * out, std::size_t capacity, std::size_t * at, char c)
{
	if (*at + 1 < capacity) {
		out[(*at)++] = c;
	}
}

} // namespace

// gamemd 0x6966D0 SerialSettingsDialog::Set_Dial_Buttons() (?)
void SerialSettingsDialog::Set_Dial_Buttons()
{
	bool const tone = Settings.DialMethod == 0; // +0x94
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x65C)) { // 0x7E14A8
		Send(button, 0xF1, tone ? 1 : 0, 0); // BM_SETCHECK
	}
	if (void * const button = Platform::Get_Dialog_Item(Window, 0x65B)) {
		Send(button, 0xF1, tone ? 0 : 1, 0);
	}
}

// gamemd 0x696590 SerialSettingsDialog::Fill_Call_Waiting() (?)
void SerialSettingsDialog::Fill_Call_Waiting()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x659); // 0x7E14A8
	if (combo == nullptr) {
		return;
	}
	Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < 4; ++i) {
		// The four texts read unchecked (0xA8DB68, read again each round).
		std::intptr_t const item = Send_Text(combo, 0x4C2, 0, session.WaitTexts.Items[i]);
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), i); // CB_SETITEMDATA
	}
	int const selection = ComboData::Find(combo, -1, Settings.CallWaitStringIndex); // 0x776E10; +0x9C
	Send(combo, 0x14E, static_cast<std::uintptr_t>(selection), 0); // CB_SETCURSEL
}

// gamemd 0x696740 SerialSettingsDialog::Show_Custom_Edit(int) (?)
void SerialSettingsDialog::Show_Custom_Edit(int id)
{
	::Show_Custom_Edit(Platform::Get_Dialog_Item(Window, id), Text); // 0x7E14A8; +0x08
}

// gamemd 0x6969C0 SerialSettingsDialog::Set_Custom_Item(int, int, char const *) (?)
void SerialSettingsDialog::Set_Custom_Item(int id, int data, char const * text)
{
	void * const combo = Platform::Get_Dialog_Item(Window, id); // 0x7E14A8
	if (combo == nullptr) {
		return;
	}
	int const index = ComboData::Find(combo, -1, data); // 0x776E10
	char item[0x80]; // the stack buffer, not cleared
	Send_Text(combo, 0x4BD, static_cast<std::uintptr_t>(index), item); // the item's narrow text
	char const * const dash = std::strchr(item, '-'); // 0x7CAF30
	if (dash == nullptr) {
		return;
	}
	if (Game_stricmp(text, dash + 1) == 0) { // 0x7C8D20
		return;
	}
	std::size_t capacity = static_cast<std::size_t>(-1);
	if constexpr (Fixes::Enabled) {
		// FIX SerialCustomItemBound: the executable's sprintf (0x7C8EF4) and strcat (in line) into its 0x80-byte stack buffer are unbounded (a long TXT_CUSTOM or text runs past it); this cuts the item's text at the buffer's end.
		capacity = sizeof(item);
	}
	// sprintf(item, "%ls ", TXT_CUSTOM) (0x83ECF4): each unit through wctomb
	// in the C locale, which ends the argument at the first unit above
	// 0xFF; "(null)" for none.
	WideChar const * const label = StringTable::LoadString("TXT_CUSTOM", nullptr, SourceFile, 0x4A3); // 0x83EBBC; 0x734E60
	std::size_t at = 0;
	if (label == nullptr) {
		for (char const * c = "(null)"; *c != '\0'; ++c) {
			Put(item, capacity, &at, *c);
		}
	} else {
		for (WideChar const * unit = label; *unit != 0 && *unit <= 0xFF; ++unit) {
			Put(item, capacity, &at, static_cast<char>(*unit));
		}
	}
	Put(item, capacity, &at, ' ');
	for (char const * c = text; *c != '\0'; ++c) { // strcat in line
		Put(item, capacity, &at, *c);
	}
	item[at] = '\0';
	Send(combo, 0x144, static_cast<std::uintptr_t>(index), 0); // CB_DELETESTRING
	int const added = static_cast<int>(Send_Text(combo, 0x4BC, 0, item));
	Send(combo, 0x151, static_cast<std::uintptr_t>(added), data); // CB_SETITEMDATA
	Send(combo, 0x14E, static_cast<std::uintptr_t>(added), 0); // CB_SETCURSEL
}

// gamemd 0x6967B0 SerialSettingsDialog::Custom_Port_Edited() (?)
void SerialSettingsDialog::Custom_Port_Edited()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x657); // 0x7E14A8
	void * const edit = Platform::Get_Dialog_Item(Window, 0x65F);
	if (combo == nullptr || edit == nullptr) {
		return;
	}
	Platform::Show_Window(edit, 0);   // SW_HIDE; 0x7E1498
	Platform::Enable_Window(edit, 0); // 0x7E14A0
	char * const text = Text; // +0x08
	Send_Text(edit, 0x4B5, 0x40, text);
	text[0x3F] = '\0'; // +0x47
	strtrim(text); // 0x727CF0
	Upper_Case(text); // 0x7DCFC4
	int data = -1;
	if (Game_stricmp(text, "3F8") == 0) { // 0x7C8D20; 0x83ECF0
		data = 0;
	} else if (Game_stricmp(text, "2F8") == 0) { // 0x83ECEC
		data = 1;
	} else if (Game_stricmp(text, "3E8") == 0) { // 0x83ECE8
		data = 2;
	} else if (Game_stricmp(text, "2E8") == 0) { // 0x83ECE4
		data = 3;
	} else if (std::strncmp(text, "COM", 3) == 0) { // 0x7CA610; 0x83ECE0
		signed char const digit = static_cast<signed char>(text[3]); // +0x0B
		if (digit >= '1' && digit <= '4') { // the jump table 0x69693C
			data = digit - '1';
		} else if (digit > '9' || digit <= '0') {
			Box("TXT_INVALID_PORT_ADDRESS", 0x440); // 0x83ECC4
			return;
		} else {
			text[4] = '\0'; // +0x0C
		}
	}
	if (data == -1) {
		Set_Custom_Item(0x657, 4, text); // 0x6969C0
		return;
	}
	Send(combo, 0x14E, static_cast<std::uintptr_t>(ComboData::Find(combo, -1, data)), 0); // 0x776E10; CB_SETCURSEL
}

// gamemd 0x696950 SerialSettingsDialog::Custom_Wait_Edited() (?)
void SerialSettingsDialog::Custom_Wait_Edited()
{
	void * const edit = Platform::Get_Dialog_Item(Window, 0x65A); // 0x7E14A8
	if (edit == nullptr) {
		return;
	}
	Platform::Show_Window(edit, 0);   // SW_HIDE; 0x7E1498
	Platform::Enable_Window(edit, 0); // 0x7E14A0
	char * const text = Text;         // +0x08
	Send_Text(edit, 0x4B5, 0x10, text);
	text[0xF] = '\0'; // +0x17
	strtrim(text);    // 0x727CF0
	Upper_Case(text); // _strupr 0x7DCFC4
	Set_Custom_Item(0x659, 3, text); // 0x6969C0
}

// gamemd 0x696AE0 SerialSettingsDialog::Add_Init_String() (?)
void SerialSettingsDialog::Add_Init_String()
{
	void * const edit = Platform::Get_Dialog_Item(Window, 0x65D); // 0x7E14A8
	void * const list = Platform::Get_Dialog_Item(Window, 0x65E);
	if (edit == nullptr || list == nullptr) {
		return;
	}
	char * const text = Text; // +0x08
	Send_Text(edit, 0x4B5, 0x80, text);
	Send_Text(edit, 0x4B4, 0, ""); // 0x889F64
	strtrim(text); // 0x727CF0
	if (text[0] == '\0') { // strlen in line
		return;
	}
	Upper_Case(text); // 0x7DCFC4
	int row = static_cast<int>(Send_Text(list, 0x4C4, static_cast<std::uintptr_t>(-1), text)); // the row of that text
	if (row == -1) {
		char * const copy = static_cast<char *>(::operator new(0x29)); // 0x7C8E17, the answer used unchecked
		std::size_t length = std::strlen(text);
		if constexpr (Fixes::Enabled) {
			// FIX SerialInitStringBound: the executable copies the whole text into the 0x29-byte block (strcpy in line), and the text can be up to 0x7F long (the edit's limit of 0x28 holds for typing, not for a long init string double-clicked into it); this cuts the copy at 0x28 characters.
			if (length > 0x28) {
				length = 0x28;
			}
		}
		std::memcpy(copy, text, length);
		copy[length] = '\0';
		row = static_cast<int>(Send_Text(list, 0x4C8, 0, copy));
		if (row == -1) {
			return; // the copy lost
		}
		SessionClass::Instance.InitStrings.AddItem(copy); // 0xA8DB4C, in line; a full list that may not grow keeps it out
	}
	Send(list, 0x186, static_cast<std::uintptr_t>(row), 0); // LB_SETCURSEL
	Send(list, 0x197, static_cast<std::uintptr_t>(row), 0); // LB_SETTOPINDEX
	Settings.InitStringIndex = row; // +0x98
}

// gamemd 0x696C40 SerialSettingsDialog::Remove_Init_String() (?)
void SerialSettingsDialog::Remove_Init_String()
{
	void * const list = Platform::Get_Dialog_Item(Window, 0x65E); // 0x7E14A8
	if (list == nullptr) {
		return;
	}
	if (static_cast<int>(Send(list, 0x18B, 0, 0)) <= 0) { // LB_GETCOUNT
		return;
	}
	int row = static_cast<int>(Send(list, 0x188, 0, 0)); // LB_GETCURSEL
	if (row == -1) {
		return;
	}
	Send(list, 0x182, static_cast<std::uintptr_t>(row), 0); // LB_DELETESTRING
	SessionClass::Instance.InitStrings.RemoveItem(row); // 0xA8DB4C, in line; the string not freed
	if (row >= static_cast<int>(Send(list, 0x18B, 0, 0))) {
		--row;
	}
	Send(list, 0x186, static_cast<std::uintptr_t>(row), 0); // LB_SETCURSEL
	Send(list, 0x197, static_cast<std::uintptr_t>(row), 0); // LB_SETTOPINDEX
	Settings.InitStringIndex = row; // +0x98
}
