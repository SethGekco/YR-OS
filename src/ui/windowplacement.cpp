#include "platform/systemcall.h"
#include "ui/windowplacement.h"

#include "ini/iniclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "ui/dialogshims.h"
#include "ui/treeviewhelpers.h"

#include <cstdio>
#include <cstring>

char WindowPlacement::KeyBuffer[0x401] = {}; // 0xB73060

// gamemd 0x776D40 WindowPlacement::Key_Name(char const *, int) (?)
char * WindowPlacement::Key_Name(char const * prefix, int number)
{
	std::size_t room = sizeof(KeyBuffer); // wsprintfA: at most 1,024 characters
	if constexpr (Fixes::Enabled) {
		// FIX WindowKeyNameBound: the executable writes the whole text
		// into its 32 bytes; this stops at the 32.
		room = 0x20;
	}
	if (prefix != nullptr) {
		std::snprintf(KeyBuffer, room, "%s%d", prefix, number); // 0x7E14B0; 0x81F31C
		return KeyBuffer;
	}
	std::snprintf(KeyBuffer, room, "%d", number); // 0x817F6C
	return KeyBuffer;
}

// ---- Saving and restoring a dialog's place (wave 26, w26b13).

char const * WindowPlacement::Section = nullptr; // 0xB73098

namespace {

constexpr unsigned GetNextItemMessage = 0x110A;   // TVM_GETNEXTITEM
constexpr unsigned ExpandMessage = 0x1102;        // TVM_EXPAND
constexpr unsigned GetItemMessage = 0x110C;       // TVM_GETITEMA
constexpr unsigned GetColumnWidthMessage = 0x101D; // LVM_GETCOLUMNWIDTH
constexpr unsigned SetColumnWidthMessage = 0x101E; // LVM_SETCOLUMNWIDTH

// GetClassNameA into `buffer` (0x40 bytes) and strcmp with `name` (in
// line).
bool Is_Class(void * window, char * buffer, char const * name)
{
	Platform::Get_Class_Name(window, buffer, 0x40); // 0x7E14DC
	return std::strcmp(buffer, name) == 0;
}

} // namespace

// gamemd 0x7768F0 WindowPlacement::Restore_Child(HWND, LPARAM) (?)
int OPENYR_CALLBACK WindowPlacement::Restore_Child(void * child, std::intptr_t param)
{
	INIClass * const ini = reinterpret_cast<INIClass *>(param);
	char text[0x40]; // the class name, then the keys
	if (Is_Class(child, text, "SysTreeView32")) { // 0x849E54
		char const * const section = Section; // 0xB73098
		int number = 0;
		for (std::intptr_t item = Platform::Send_Message(child, GetNextItemMessage, 0, 0); item != 0;
			 item = Platform::Send_Message(child, GetNextItemMessage, 1, item)) { // TVGN_ROOT, TVGN_NEXT
			++number;
			std::snprintf(text, sizeof(text), "TV%d", number); // 0x7E14B0; 0x849E4C
			bool const expanded = ini->ReadBool(section, text, false); // 0x5295F0
			Platform::Send_Message(child, ExpandMessage, expanded ? 2u : 1u, item); // TVE_EXPAND, TVE_COLLAPSE
		}
	}
	if (Is_Class(child, text, "SysListView32") && child != nullptr) { // 0x849E3C
		char const * const section = Section;
		for (int column = 0; column < 10; ++column) {
			std::snprintf(text, sizeof(text), "LV%d", column); // 0x849E34
			int const width = static_cast<int>(
				Platform::Send_Message(child, GetColumnWidthMessage, static_cast<std::uintptr_t>(column), 0));
			unsigned const read = static_cast<unsigned>(ini->ReadInteger(section, text, width)); // 0x5276D0
			if (read < 1000) { // jae: unsigned
				Platform::Send_Message(child, SetColumnWidthMessage, static_cast<std::uintptr_t>(column),
					static_cast<std::intptr_t>(read & 0xFFFF));
			}
		}
	}
	return 1;
}

// gamemd 0x776A70 WindowPlacement::Restore(char const *, HWND, INIClass *) (?)
void WindowPlacement::Restore(char const * section, void * window, INIClass * ini)
{
	if (window == nullptr) {
		return;
	}
	LTRBStruct rect{}; // Modelling: zeroed (the stack's when GetWindowRect fails)
	Platform::Get_Window_Rect(window, &rect); // 0x7E13BC
	int x = ini->ReadInteger(section, "X", rect.Left); // 0x84968C
	int y = ini->ReadInteger(section, "Y", rect.Top);  // 0x849E64
	int const wide = Platform::Get_System_Metrics(0); // SM_CXSCREEN; 0x7E13EC
	if (rect.Right - rect.Left + x > wide) {
		x = wide - rect.Right + rect.Left;
	}
	int const high = Platform::Get_System_Metrics(1); // SM_CYSCREEN
	if (rect.Bottom - rect.Top + y > high) {
		y = high - rect.Bottom + rect.Top;
	}
	if (x < 0) {
		x = 0;
	}
	if (y < 0) {
		y = 0;
	}
	Platform::Set_Window_Pos(window, nullptr, x, y, 0, 0, 5); // 0x7E13F0 SWP_NOSIZE | SWP_NOZORDER
	Section = section;
	Platform::Enum_Child_Windows(window, &Restore_Child, reinterpret_cast<std::intptr_t>(ini)); // 0x7E14E4
}

// gamemd 0x776B40 WindowPlacement::Save_Child(HWND, LPARAM) (?)
int OPENYR_CALLBACK WindowPlacement::Save_Child(void * child, std::intptr_t param)
{
	INIClass * const ini = reinterpret_cast<INIClass *>(param);
	char key[0x20];
	char name[0x40]; // the class name; the TVITEMA in its first bytes
	if (Is_Class(child, name, "SysTreeView32")) {
		char const * const section = Section;
		int number = 0;
		for (std::intptr_t item = Platform::Send_Message(child, GetNextItemMessage, 0, 0); item != 0;
			 item = Platform::Send_Message(child, GetNextItemMessage, 1, item)) {
			++number;
			std::snprintf(key, sizeof(key), "TV%d", number);
			// Modelling: the fields the mask does not name are zero here
			// (the class name's bytes in the executable).
			TreeView::Item state{};
			state.Mask = 0x18;      // TVIF_STATE | TVIF_HANDLE
			state.StateMask = 0x20; // TVIS_EXPANDED
			state.Handle = reinterpret_cast<void *>(item);
			if (Platform::Send_Message(child, GetItemMessage, 0, reinterpret_cast<std::intptr_t>(&state)) != 0) {
				// The bool is the low byte of the argument slot it reuses.
				bool const expanded = (state.State & 0x20) != 0;
				ini->WriteBool(section, key, expanded); // 0x529560
			}
		}
	}
	if (Is_Class(child, name, "SysListView32") && child != nullptr) {
		char const * const section = Section;
		for (int column = 0; column < 10; ++column) {
			std::snprintf(key, sizeof(key), "LV%d", column);
			auto const width = static_cast<unsigned>(
				Platform::Send_Message(child, GetColumnWidthMessage, static_cast<std::uintptr_t>(column), 0));
			if (width < 1000) {
				ini->WriteInteger(section, key, static_cast<int>(width), 0); // 0x5275C0
			}
		}
	}
	return 1;
}

// gamemd 0x776CD0 WindowPlacement::Save(char const *, HWND, INIClass *) (?)
void WindowPlacement::Save(char const * section, void * window, INIClass * ini)
{
	if (window == nullptr) {
		return;
	}
	LTRBStruct rect{}; // Modelling: zeroed, as in Restore
	Platform::Get_Window_Rect(window, &rect);
	ini->WriteInteger(section, "X", rect.Left, 0);
	ini->WriteInteger(section, "Y", rect.Top, 0);
	Section = section;
	Platform::Enum_Child_Windows(window, &Save_Child, reinterpret_cast<std::intptr_t>(ini));
}
