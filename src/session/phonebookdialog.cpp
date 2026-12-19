// The modem game's phone book dialog (wave 22u, upper range;
// phonebookdialog.h).

#include "platform/systemcall.h"
#include "session/phonebookdialog.h"

#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/phoneentrydialog.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <new>

namespace {

// The units of an entry's name (+0x70).
constexpr std::size_t NameUnits = sizeof(PhoneEntryType::Name) / sizeof(WideChar);

// The sort's comparator: the names (wcscmp 0x7CA5D3, by unit) and, when
// they are the same, the numbers (strcmp in line, by unsigned byte).
// gamemd 0x631C10 PhoneBookDialogClass By_Name_Then_Number(void const *, void const *) (?)
int By_Name_Then_Number(void const * left, void const * right)
{
	PhoneEntryType const * const a = *static_cast<PhoneEntryType * const *>(left);
	PhoneEntryType const * const b = *static_cast<PhoneEntryType * const *>(right);
	WideChar const * const nameA = a->Name;
	WideChar const * const nameB = b->Name;
	for (std::size_t i = 0;; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX phone-name-bound: the executable's wcscmp reads two names
			// that agree for all their 21 units on past them (into the
			// numbers and beyond the entries); this stops there, the names
			// the same.
			if (i == NameUnits) {
				break;
			}
		}
		if (nameA[i] != nameB[i]) {
			return nameA[i] < nameB[i] ? -1 : 1;
		}
		if (nameA[i] == 0) {
			break;
		}
	}
	int const numbers = std::strcmp(a->Number, b->Number); // +0x9A
	return numbers < 0 ? -1 : (numbers > 0 ? 1 : 0);
}

// swprintf (0x7CA564) into the row's text buffer (0x50 units on the
// executable's stack).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// A column of row `row`: kind 1 and `text` in the cell's label
// (WideWstring::Set 0x7B7600), sent as message 0x4A8 (wParam row << 16 |
// column).
void Set_Column(void * list, NetShare::ListCell & cell, int row, unsigned column, WideChar const * text)
{
	cell.Kind = 1;
	cell.Label.Set(text);
	Platform::Send_Message(list, 0x4A8, (static_cast<std::uintptr_t>(row) & 0xFFFF) << 16 | column,
		reinterpret_cast<std::intptr_t>(&cell)); // SendMessageA 0x7E14A4
}

} // namespace

// gamemd 0x631060 PhoneBookDialogClass::Fill_List() (?)
void PhoneBookDialogClass::Fill_List()
{
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell & cell = *OwnerDraw::Construct_List_Cell(storage); // 0x600630
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<PhoneEntryType *> & book = session.PhoneBook; // 0xA8DB34
	void * const list = Platform::Get_Dialog_Item(Window, 0x5E0); // +0x00; GetDlgItem 0x7E14A8
	if (list != nullptr) {
		Platform::Send_Message(list, 0x184, 0, 0); // LB_RESETCONTENT
		if (book.Count > 1) { // 0xA8DB44
			// 0xA8DB38; 0x7C8B48. The width is a pointer's (4 in the executable).
			CRT_qsort(book.Items, static_cast<std::size_t>(book.Count), sizeof(PhoneEntryType *), &By_Name_Then_Number);
		}
		for (int i = 0; i < book.Count; ++i) {
			PhoneEntryType const * const entry = book.Items[i];
			WideChar text[0x50];
			WideChar const * const name = entry->Name; // +0x70
			if (name[0] == 0) { // wcslen 0x7CA405
				std::memcpy(text, u" ", sizeof(u" ")); // wcscpy 0x7CA489; 0x82083C
			} else {
				// wcsncpy 0x7CA422, 20 units: the name to its terminator, the
				// rest of the 20 zeros.
				std::size_t n = 0;
				for (; n < 0x14 && name[n] != 0; ++n) {
					text[n] = name[n];
				}
				for (; n < 0x14; ++n) {
					text[n] = 0;
				}
				text[0x14] = 0;
			}
			int const row = static_cast<int>(Platform::Send_Message(list, 0x4CD, 0,
				reinterpret_cast<std::intptr_t>(text)));
			if (entry->Number[0] == 0) { // +0x9A
				std::memcpy(text, u" ", sizeof(u" "));
			} else {
				char number[0x15];
				std::strncpy(number, entry->Number, 0x14); // 0x7C91D0
				number[0x14] = 0;
				Format(text, 0x50, u"%hs", number); // 0x835874
			}
			Set_Column(list, cell, row, 0x96, text);
			if (entry->Settings.Baud != -1) { // +0x08
				Format(text, 0x50, u"%d", entry->Settings.Baud); // 0x81B3D0
			} else {
				Format(text, 0x50, u"[%s]", // 0x82A05C
					StringTable::LoadString("TXT_DEFAULT", nullptr, "D:\\ra2mdpost\\PhoneEd.cpp", 0x141)); // 0x734E60; 0x836794
			}
			Set_Column(list, cell, row, 0x113, text);
		}
		int & index = session.PhoneIndex; // +0x2884, 0xA8DABC
		bool select = true;
		if (Platform::Send_Message(list, 0x18B, 0, 0) == 0 || index < -1) { // LB_GETCOUNT
			index = -1;
			select = false;
		} else if (index >= Platform::Send_Message(list, 0x18B, 0, 0)) {
			index = 0;
		} else if (index <= -1) {
			select = false;
		}
		if (select) {
			Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(index), 0); // LB_SETCURSEL
			if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5)) {
				Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>(book.Items[index]->Number)); // +0x9A
			}
		}
	}
	cell.Text.~WideWstring();  // 0x7B6760
	cell.Label.~WideWstring();
}

// ---- Wave 24d (dialogs): the run, the procedure and the buttons.

namespace {

// A new entry as the buttons make it (operator new 0x7C8E17, 0xB0 bytes in
// the executable; null when it fails): the default settings, the modem
// name and the rest left as the heap gave them (zero here).
PhoneEntryType * New_Entry()
{
	void * const block = ::operator new(sizeof(PhoneEntryType), std::nothrow);
	if (block == nullptr) {
		return nullptr;
	}
	PhoneEntryType * const entry = new (block) PhoneEntryType;
	SerialSettingsType & settings = entry->Settings;
	settings.Port = 0;
	settings.IRQ = -1;
	settings.Baud = -1;
	settings.DialMethod = 0;
	settings.InitStringIndex = -1;
	settings.CallWaitStringIndex = 3;
	settings.CallWaitString[0] = '\0';
	return entry;
}

// PhoneIndex set to `entry`'s place in the phone book (the walk in line),
// -1 when it is not there.
void Index_Of(PhoneEntryType const * entry)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<PhoneEntryType *> const & book = session.PhoneBook; // 0xA8DB34
	for (int i = 0; i < book.Count; ++i) { // 0xA8DB44
		if (book.Items[i] == entry) {
			session.PhoneIndex = i; // 0xA8DABC
			return;
		}
	}
	session.PhoneIndex = -1;
}

} // namespace

// gamemd 0x630B90 PhoneBookDialogClass::Run() (?)
bool PhoneBookDialogClass::Run()
{
	Window = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xEE)), &Dialog_Proc, 0); // 0x622650
	if (Window != nullptr) {
		Changed = false;
		Result = -1;
		Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(this)); // DWL_USER; 0x7E1470
		Fill_List(); // 0x631060
		UI::FocusOnWindow(Window); // 0x622800
		while (Result < 0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(Window); // 0x622720
		if (Changed) {
			SessionClass::Instance.Write_Settings(); // 0x6990A0
		}
	}
	return Result == 1;
}

// gamemd 0x630C10 PhoneBookDialogClass::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
// The out-of-line Show_Selected and Delete_Entry are in line in it.
std::intptr_t OPENYR_CALLBACK PhoneBookDialogClass::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const standard = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (standard != 0) {
		return standard;
	}
	auto * const self = reinterpret_cast<PhoneBookDialogClass *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	if (message == 0x497) {
		Platform::Send_Dialog_Item_Message(dialog, 0x5E5, 0xC5, 0x14, 0); // EM_LIMITTEXT 20; 0x7E1490
		Platform::Send_Dialog_Item_Message(dialog, 0x5E0, 0x4A6, 0x90, 2); // the columns
		Platform::Send_Dialog_Item_Message(dialog, 0x5E0, 0x4A6, 0x79, 0x96);
		Platform::Send_Dialog_Item_Message(dialog, 0x5E0, 0x4A6, 0, 0x113);
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const code = static_cast<unsigned>(wParam >> 16);
	switch (id) {
	case 1: // OK
		if (code == 0 && self->Choose_Number()) { // 0x630EA0
			self->Result = 1;
		}
		return 0;

	case 2: // cancel
		if (code == 0) {
			self->Result = 2;
		}
		return 0;

	case 0x53B: // delete the selected entry (Delete_Entry in line)
		if (code == 0) {
			self->Delete_Entry();
		}
		return 0;

	case 0x5E0: // the list (LBN_SELCHANGE): the entry's number shown
		if (code == 1) {
			self->Show_Selected(); // in line
		}
		return 0;

	case 0x5E4: // edit
		if (code == 0) {
			self->Edit_Entry(); // 0x631500
		}
		return 0;

	case 0x661: // add
		if (code == 0) {
			self->Add_Entry(); // 0x631380
		}
		return 0;

	default:
		return 0;
	}
}

// gamemd 0x630EA0 PhoneBookDialogClass::Choose_Number() (?)
bool PhoneBookDialogClass::Choose_Number()
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<PhoneEntryType *> & book = session.PhoneBook; // 0xA8DB34
	Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5E5), 0x4B5, 0x15, reinterpret_cast<std::intptr_t>(Number)); // +0x09
	session.PhoneIndex = static_cast<int>(Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5E0), 0x188, 0, 0)); // LB_GETCURSEL
	if (session.PhoneIndex != -1 && std::strcmp(book.Items[session.PhoneIndex]->Number, Number) == 0) { // +0x9A; in line
		return true;
	}
	if (Number[0] == '\0') { // strlen in line
		return false;
	}
	PhoneEntryType * const entry = New_Entry(); // the settings set after the texts in the executable
	if (entry == nullptr) {
		return false;
	}
	WideChar const * const none = StringTable::LoadString("TXT_NONAME", nullptr, "D:\\ra2mdpost\\PhoneEd.cpp", 0xE7); // 0x83676C, 0x836778; 0x734E60
	std::size_t n = 0;
	if constexpr (Fixes::Enabled) {
		// FIX phone-book-noname-bound: the executable copies the text
		// unbounded (wcscpy 0x7CA489) into the 21 units of the name; this
		// copies at most 20 and the terminator.
		while (n + 1 < NameUnits && none[n] != 0) {
			entry->Name[n] = none[n];
			++n;
		}
		entry->Name[n] = 0;
	} else {
		do {
			entry->Name[n] = none[n];
		} while (none[n++] != 0);
	}
	std::strcpy(entry->Number, Number); // in line; at most 20 bytes from the edit
	book.AddItem(entry); // in line (a failed growth drops the entry)
	Fill_List();
	Changed = true;
	Index_Of(entry);
	return true;
}

// gamemd 0x631380 PhoneBookDialogClass::Add_Entry() (?)
void PhoneBookDialogClass::Add_Entry()
{
	PhoneEntryType * const entry = New_Entry();
	if (entry == nullptr) {
		return;
	}
	entry->Name[0] = 0;       // +0x70
	entry->Number[0] = '\0';  // +0x9A
	Platform::Show_Window(Window, 0); // SW_HIDE; 0x7E1498
	Platform::Update_Window(Game::hWnd); // 0x7E146C; 0xB73550
	PhoneEntryDialog editor; // on the stack, not constructed
	if (editor.Run(entry)) { // 0x6316E0
		SessionClass & session = SessionClass::Instance;
		session.PhoneBook.AddItem(entry); // in line
		Changed = true;
		Fill_List();
		Index_Of(entry);
		if (session.PhoneIndex >= 0) {
			if (void * const list = Platform::Get_Dialog_Item(Window, 0x5E0)) {
				Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(session.PhoneIndex), 0); // LB_SETCURSEL
			}
			if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5)) {
				Platform::Send_Message(edit, 0x4B4, 0,
					reinterpret_cast<std::intptr_t>(session.PhoneBook.Items[session.PhoneIndex]->Number));
			}
		}
	} else {
		::operator delete(entry); // 0x7C8B3D
	}
	Platform::Show_Window(Window, 5); // SW_SHOW
}

// gamemd 0x631500 PhoneBookDialogClass::Edit_Entry() (?)
void PhoneBookDialogClass::Edit_Entry()
{
	SessionClass & session = SessionClass::Instance;
	void * const list = Platform::Get_Dialog_Item(Window, 0x5E0);
	if (list != nullptr) {
		session.PhoneIndex = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
	}
	if (session.PhoneIndex <= -1) {
		return;
	}
	void * const block = ::operator new(sizeof(PhoneEntryType), std::nothrow); // 0x7C8E17
	if (block == nullptr) {
		return;
	}
	PhoneEntryType * const original = session.PhoneBook.Items[session.PhoneIndex]; // read unchecked
	PhoneEntryType * const copy = new (block) PhoneEntryType(*original); // rep movsd, 0x2C words
	Platform::Show_Window(Window, 0);
	Platform::Update_Window(Game::hWnd);
	PhoneEntryDialog editor;
	if (editor.Run(copy)) {
		Changed = true;
		*original = *copy;
		Fill_List();
		Index_Of(original);
		if (session.PhoneIndex >= 0) {
			Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(session.PhoneIndex), 0); // LB_SETCURSEL
			if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5)) {
				Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>(original->Number));
			}
		}
	}
	Platform::Show_Window(Window, 5);
	::operator delete(copy); // 0x7C8B3D
}

// gamemd 0x631300 PhoneBookDialogClass::Show_Selected() (?)
void PhoneBookDialogClass::Show_Selected()
{
	SessionClass & session = SessionClass::Instance;
	void * const list = Platform::Get_Dialog_Item(Window, 0x5E0); // 0x7E14A8
	if (list == nullptr || Platform::Send_Message(list, 0x18B, 0, 0) <= 0) { // LB_GETCOUNT; 0x7E14A4
		return;
	}
	int const index = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
	session.PhoneIndex = index; // 0xA8DABC
	if (index <= -1) {
		return;
	}
	// The edit is not checked for null (a message to no window does
	// nothing; SetFocus on none takes the focus away).
	void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5);
	Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>(session.PhoneBook.Items[index]->Number)); // +0x9A
	Platform::Set_Focus(edit); // 0x7E13CC
}

// gamemd 0x631640 PhoneBookDialogClass::Delete_Entry() (?)
void PhoneBookDialogClass::Delete_Entry()
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<PhoneEntryType *> & book = session.PhoneBook; // 0xA8DB34
	void * const list = Platform::Get_Dialog_Item(Window, 0x5E0); // 0x7E14A8
	if (list == nullptr) {
		return;
	}
	int const index = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL; 0x7E14A4
	session.PhoneIndex = index; // 0xA8DABC
	if (index <= -1) {
		return;
	}
	// The vector's Delete in line: the items after it moved down, the
	// count one less. Quirk kept: the entry itself is not freed.
	if (index < book.Count) {
		--book.Count;
		for (int i = index; i < book.Count; ++i) {
			book.Items[i] = book.Items[i + 1];
		}
	}
	Changed = true; // +0x08
	Fill_List();    // 0x631060
	if (session.PhoneIndex == -1) {
		if (void * const edit = Platform::Get_Dialog_Item(Window, 0x5E5)) {
			Platform::Send_Message(edit, 0x4B4, 0, reinterpret_cast<std::intptr_t>("")); // 0x889F64
		}
	}
}
