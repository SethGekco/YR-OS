// A dialog's place saved and restored in an INI (wave 26, w26b13): Save
// writes X and Y and Save_Child the tree's root items' expanded states
// (TV1, TV2) and the list's column widths below 1,000 (LV0 ..); Restore
// reads X and Y back, pulled onto the screen and not below 0, moves the
// window (no size, no Z order) and Restore_Child expands or collapses the
// roots and sets the columns read below 1,000 (unsigned). Nothing for a
// null window. Expected values by hand from the disassembly.
// VERIFIES 0x7768F0
// VERIFIES 0x776A70
// VERIFIES 0x776B40
// VERIFIES 0x776CD0
#include "ini/iniclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/structures.h"
#include "ui/dialogshims.h"
#include "ui/treeviewhelpers.h"
#include "ui/windowplacement.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

void * Window(std::intptr_t value)
{
	return reinterpret_cast<void *>(value);
}

void * const Dialog = Window(0xD1A);
void * const Tree = Window(0x7EE);
void * const List = Window(0x1157);
void * const Button = Window(0xB77);
std::intptr_t const Item1 = 0x101;
std::intptr_t const Item2 = 0x102;

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

std::vector<Sent> Messages;
std::vector<void *> Enumerated;
int Moves = 0;
int MovedX = 0;
int MovedY = 0;
unsigned MovedFlags = 0;
int Widths[10] = {50, 1000, -1, 999, 60, 61, 62, 63, 64, 65};

void Install()
{
	Platform::ClassNameHandler = [](void * window, char * buffer, int size) {
		char const * const name = window == Tree ? "SysTreeView32" : window == List ? "SysListView32" : "Button";
		std::snprintf(buffer, static_cast<std::size_t>(size), "%s", name);
		return static_cast<int>(std::strlen(buffer));
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		if (parent != Dialog) {
			return 0;
		}
		for (void * child : {Tree, List, Button}) {
			Enumerated.push_back(child);
			if (proc(child, param) == 0) {
				break;
			}
		}
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
								   std::intptr_t lParam) -> std::intptr_t {
		Messages.push_back({window, message, wParam, lParam});
		if (window == Tree && message == 0x110A) {
			if (wParam == 0) {
				return Item1;
			}
			return lParam == Item1 ? Item2 : 0;
		}
		if (window == Tree && message == 0x110C) {
			auto * const item = reinterpret_cast<TreeView::Item *>(lParam);
			if (item->Mask != 0x18 || item->StateMask != 0x20) {
				return 0;
			}
			item->State = reinterpret_cast<std::intptr_t>(item->Handle) == Item1 ? 0x22u : 0x2u;
			return 1;
		}
		if (window == List && message == 0x101D && wParam < 10) {
			return Widths[wParam];
		}
		return 0;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window != Dialog) {
			return 0;
		}
		*rect = LTRBStruct{10, 20, 110, 220};
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) { return index == 0 ? 640 : index == 1 ? 480 : 0; };
	Platform::WindowPosHandler = [](void * window, void * after, int x, int y, int width, int height,
								 unsigned flags) {
		if (window == Dialog && after == nullptr && width == 0 && height == 0) {
			++Moves;
			MovedX = x;
			MovedY = y;
			MovedFlags = flags;
		}
		return 1;
	};
}

void TestSave()
{
	INIClass ini;
	Messages.clear();
	Enumerated.clear();
	WindowPlacement::Save("Dlg", nullptr, &ini);
	Check("save: no window, nothing", Messages.empty() && Enumerated.empty() && ini.ReadInteger("Dlg", "X", -9) == -9);

	WindowPlacement::Save("Dlg", Dialog, &ini);
	Check("save: the corner", ini.ReadInteger("Dlg", "X", -9) == 10 && ini.ReadInteger("Dlg", "Y", -9) == 20);
	Check("save: the section kept, each child", WindowPlacement::Section != nullptr
		&& std::strcmp(WindowPlacement::Section, "Dlg") == 0 && Enumerated.size() == 3);
	Check("save: the roots' states", ini.ReadBool("Dlg", "TV1", false) && !ini.ReadBool("Dlg", "TV2", true)
		&& ini.ReadInteger("Dlg", "TV3", -9) == -9);
	Check("save: the columns below 1,000", ini.ReadInteger("Dlg", "LV0", -9) == 50
		&& ini.ReadInteger("Dlg", "LV1", -9) == -9 && ini.ReadInteger("Dlg", "LV2", -9) == -9
		&& ini.ReadInteger("Dlg", "LV3", -9) == 999 && ini.ReadInteger("Dlg", "LV9", -9) == 65
		&& ini.ReadInteger("Dlg", "LV10", -9) == -9);
	Check("save: callbacks answer 1", WindowPlacement::Save_Child(Button, reinterpret_cast<std::intptr_t>(&ini)) == 1);
}

void TestRestore()
{
	INIClass ini;
	ini.WriteInteger("Dlg", "X", 600, 0);
	ini.WriteInteger("Dlg", "Y", -5, 0);
	ini.WriteBool("Dlg", "TV1", true);
	ini.WriteInteger("Dlg", "LV0", 77, 0);
	ini.WriteInteger("Dlg", "LV2", -3, 0);
	ini.WriteInteger("Dlg", "LV3", 999, 0);
	Messages.clear();
	Enumerated.clear();
	Moves = 0;
	WindowPlacement::Restore("Dlg", nullptr, &ini);
	Check("restore: no window, nothing", Messages.empty() && Enumerated.empty() && Moves == 0);

	WindowPlacement::Restore("Dlg", Dialog, &ini);
	// 100 wide at 600 is past 640: 640 - 110 + 10; -5 is pulled to 0.
	Check("restore: moved onto the screen", Moves == 1 && MovedX == 540 && MovedY == 0 && MovedFlags == 5);
	std::vector<Sent> expands;
	std::vector<Sent> columns;
	for (Sent const & sent : Messages) {
		if (sent.Message == 0x1102) {
			expands.push_back(sent);
		}
		if (sent.Message == 0x101E) {
			columns.push_back(sent);
		}
	}
	Check("restore: TV1 expanded, TV2 collapsed", expands.size() == 2 && expands[0].WParam == 2
		&& expands[0].LParam == Item1 && expands[1].WParam == 1 && expands[1].LParam == Item2);
	// LV0 77; LV1 its own 1,000 (not set); LV2 -3 (unsigned, not set);
	// LV3 999; LV4 .. LV9 their own widths.
	bool ok = columns.size() == 8 && columns[0].WParam == 0 && columns[0].LParam == 77 && columns[1].WParam == 3
		&& columns[1].LParam == 999;
	for (int i = 4; i < 10 && ok; ++i) {
		ok = columns[static_cast<std::size_t>(i - 2)].WParam == static_cast<std::uintptr_t>(i)
			&& columns[static_cast<std::size_t>(i - 2)].LParam == Widths[i];
	}
	Check("restore: the columns below 1,000", ok);

	// Inside the screen: kept.
	INIClass inside;
	inside.WriteInteger("Dlg", "X", 30, 0);
	inside.WriteInteger("Dlg", "Y", 40, 0);
	WindowPlacement::Restore("Dlg", Dialog, &inside);
	Check("restore: kept inside", Moves == 2 && MovedX == 30 && MovedY == 40);
	// Not in the file: the window's own corner.
	INIClass empty;
	WindowPlacement::Restore("Other", Dialog, &empty);
	Check("restore: the corner by default", Moves == 3 && MovedX == 10 && MovedY == 20
		&& std::strcmp(WindowPlacement::Section, "Other") == 0);
	Check("restore: callbacks answer 1",
		WindowPlacement::Restore_Child(Button, reinterpret_cast<std::intptr_t>(&empty)) == 1);
}

} // namespace

int main()
{
	Install();
	TestSave();
	TestRestore();
	WindowPlacement::Section = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
