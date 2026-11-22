// The modem game's phone book dialog (wave 22u, upper range;
// phonebookdialog.h).

#include "session/phonebookdialog.h"

#include "platform/window.h"
#include "platform/wprintf.h"
#include "runtime/qsort.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>

namespace {

// The entry's name (wide text in its Name bytes, +0x70), at most its 21
// units. Deliberate: cut there (the executable's wcslen and wcscmp read on
// to the terminator).
void Name_Of(PhoneEntryType const * entry, WideChar (&name)[sizeof(PhoneEntryType::Name) / sizeof(WideChar) + 1])
{
	std::memcpy(name, entry->Name, sizeof(entry->Name));
	name[sizeof(entry->Name) / sizeof(WideChar)] = 0;
}

// The sort's comparator (0x631C10, not in the ledger): the names (wcscmp
// 0x7CA5D3, by unit) and, when they are the same, the numbers (strcmp in
// line, by unsigned byte).
int By_Name_Then_Number(void const * left, void const * right)
{
	PhoneEntryType const * const a = *static_cast<PhoneEntryType * const *>(left);
	PhoneEntryType const * const b = *static_cast<PhoneEntryType * const *>(right);
	WideChar nameA[sizeof(PhoneEntryType::Name) / sizeof(WideChar) + 1];
	WideChar nameB[sizeof(PhoneEntryType::Name) / sizeof(WideChar) + 1];
	Name_Of(a, nameA);
	Name_Of(b, nameB);
	for (int i = 0;; ++i) {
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
			WideChar name[sizeof(PhoneEntryType::Name) / sizeof(WideChar) + 1];
			Name_Of(entry, name);
			if (name[0] == 0) { // wcslen 0x7CA405
				std::memcpy(text, u" ", sizeof(u" ")); // wcscpy 0x7CA489; 0x82083C
			} else {
				std::memcpy(text, name, 0x14 * sizeof(WideChar)); // wcsncpy 0x7CA422, 20 units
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
