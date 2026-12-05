// VERIFIES 0x631060
// VERIFIES 0x631C10
// PhoneBookDialogClass::Fill_List (wave 22u, upper range): the list emptied,
// the phone book sorted (wide name, then number) only with two or more
// entries, a row per entry (the name cut to 20 characters, " " for an
// empty one; the number in column 0x96, " " when empty; the baud in column
// 0x113, "[MISSING:'TXT_DEFAULT']" for -1, the table loaded without
// labels), then PhoneIndex held to the list and its row selected with its
// number in control 0x5E5; nothing at all without the list. Expected values
// by hand from the disassembly.

#include "platform/window.h"
#include "session/phonebookdialog.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/netshare.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

char Dialog = 0;
char List = 0;
char Edit = 0;
bool HasList = true;
std::vector<std::string> Rows;   // the rows added (message 0x4CD)
std::vector<std::string> Cells;  // "row,column:text" (message 0x4A8)
std::vector<std::string> Others; // the other messages
int Selected = -9;
std::string EditText;

void * Item(void * dialog, int id)
{
	if (dialog != &Dialog) {
		return nullptr;
	}
	if (id == 0x5E0) {
		return HasList ? &List : nullptr;
	}
	return id == 0x5E5 ? &Edit : nullptr;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == &Edit && message == 0x4B4) {
		EditText = reinterpret_cast<char const *>(lParam);
		return 0;
	}
	if (window != &List) {
		Others.push_back("?");
		return 0;
	}
	switch (message) {
	case 0x184:
		Rows.clear();
		Others.push_back("reset");
		return 0;
	case 0x4CD:
		Rows.push_back(Narrow(reinterpret_cast<WideChar const *>(lParam)));
		return static_cast<std::intptr_t>(Rows.size() - 1);
	case 0x4A8: {
		auto const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
		Cells.push_back(std::to_string(wParam >> 16) + "," + std::to_string(wParam & 0xFFFF) + ":"
			+ std::to_string(cell->Kind) + ":" + Narrow(cell->Label.Buffer));
		return 0;
	}
	case 0x18B:
		return static_cast<std::intptr_t>(Rows.size());
	case 0x186:
		Selected = static_cast<int>(wParam);
		return 0;
	default:
		Others.push_back(std::to_string(message));
		return 0;
	}
}

PhoneEntryType * Entry(char16_t const * name, char const * number, int baud)
{
	PhoneEntryType * const entry = new (::operator new(sizeof(PhoneEntryType))) PhoneEntryType;
	std::memset(entry->Name, 0, sizeof(entry->Name));
	std::size_t length = 0;
	while (name[length] != 0) {
		++length;
	}
	std::memcpy(entry->Name, name, length * sizeof(char16_t));
	std::strcpy(entry->Number, number);
	entry->Settings.Baud = baud;
	return entry;
}

void Reset()
{
	Rows.clear();
	Cells.clear();
	Others.clear();
	Selected = -9;
	EditText.clear();
	HasList = true;
}

void Clear_Book()
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < session.PhoneBook.Count; ++i) {
		::operator delete(session.PhoneBook.Items[i]);
	}
	session.PhoneBook.Clear();
}

} // namespace

int main()
{
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	SessionClass & session = SessionClass::Instance;
	PhoneBookDialogClass dialog;
	dialog.Window = &Dialog;

	// Sorted: "Ann" before "Bob" (two "Bob"s by number: "1" before "2"),
	// "bob" after (lower case sorts later); the empty name first.
	session.PhoneBook.AddItem(Entry(u"bob", "", 2400));
	session.PhoneBook.AddItem(Entry(u"Bob", "2", -1));
	session.PhoneBook.AddItem(Entry(u"Ann", "555-1234", 9600));
	session.PhoneBook.AddItem(Entry(u"Bob", "1", 14400));
	session.PhoneBook.AddItem(Entry(u"", "7", 300));
	session.PhoneBook.AddItem(Entry(u"ABCDEFGHIJKLMNOPQRSTU", "123456789012345678901", 1200));
	Reset();
	session.PhoneIndex = 2;
	dialog.Fill_List();
	Check("rows: reset, then sorted, names cut to 20, an empty one a space", Others == std::vector<std::string>{"reset"}
		&& Rows == std::vector<std::string>{" ", "ABCDEFGHIJKLMNOPQRST", "Ann", "Bob", "Bob", "bob"});
	Check("cells: number and baud per row (the number cut to 20, a space when empty, [default] for -1)",
		Cells == std::vector<std::string>{"0,150:1:7", "0,275:1:300", "1,150:1:12345678901234567890", "1,275:1:1200",
			"2,150:1:555-1234", "2,275:1:9600", "3,150:1:1", "3,275:1:14400", "4,150:1:2",
			"4,275:1:[MISSING:'TXT_DEFAULT']", "5,150:1: ", "5,275:1:2400"});
	Check("PhoneIndex 2 selected, its number shown", session.PhoneIndex == 2 && Selected == 2 && EditText == "555-1234");
	Check("the phone book itself sorted", std::strcmp(session.PhoneBook.Items[2]->Number, "555-1234") == 0
		&& std::strcmp(session.PhoneBook.Items[4]->Number, "2") == 0);

	// Past the end: 0. Below -1: -1, nothing selected. -1: kept, nothing.
	Reset();
	session.PhoneIndex = 6;
	dialog.Fill_List();
	Check("past the end: 0", session.PhoneIndex == 0 && Selected == 0 && EditText == "7");
	Reset();
	session.PhoneIndex = -5;
	dialog.Fill_List();
	Check("below -1: -1, nothing selected", session.PhoneIndex == -1 && Selected == -9 && EditText.empty());
	Reset();
	session.PhoneIndex = -1;
	dialog.Fill_List();
	Check("-1: kept, nothing selected", session.PhoneIndex == -1 && Selected == -9);

	// One entry is not sorted; an empty book gives -1.
	Clear_Book();
	session.PhoneBook.AddItem(Entry(u"Zed", "9", 1));
	Reset();
	session.PhoneIndex = 0;
	dialog.Fill_List();
	Check("one entry", Rows == std::vector<std::string>{"Zed"} && Selected == 0 && EditText == "9");
	Clear_Book();
	Reset();
	session.PhoneIndex = 3;
	dialog.Fill_List();
	Check("empty: -1", Rows.empty() && session.PhoneIndex == -1 && Selected == -9);

	// No list: nothing.
	Reset();
	HasList = false;
	session.PhoneIndex = 3;
	dialog.Fill_List();
	Check("no list: nothing", Others.empty() && session.PhoneIndex == 3);

	session.PhoneIndex = 0;
	StringTable::Unload();
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	if (failures == 0) {
		std::printf("w22u_b_phonebook: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
