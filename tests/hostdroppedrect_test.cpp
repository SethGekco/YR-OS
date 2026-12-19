// The host's answer to CB_GETDROPPEDCONTROLRECT made Windows'
// (Platform::CorrectHostDroppedRect in Platform::Send_Message). Windows
// answers from a combo box's top to its list's bottom; Wine 11 answers the
// list's height alone. gamemd sizes every dialog combo box by the answer
// (OwnerDraw::ScaleControl, 0x775BC0: the box moved to the answer's height
// and one) and measures its drop window by it (OwnerDraw::ComboBoxHandler,
// CB_SHOWDROPDOWN: rows = (height - 1) / item height; fewer rows than items
// scroll). Under Wine the skirmish players' boxes (74 dialog units, 120
// rows at 800x600) came out with three rows of their four. Under Wine
// (the win32 suite) this works a real combo box of that size the game's
// way; natively there is no host and only the switches are checked.
#include "platform/window.h"
#include "platform/windowops.h"

#include <cstdio>
#include <initializer_list>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

#ifdef _WIN32
int Height(RECT const & rect)
{
	return rect.bottom - rect.top;
}

// The skirmish players' box: 150 by 120 rows at 800x600 (the template's
// 100 by 74 dialog units, MS Sans Serif 8), four items 23 rows high (the
// game's font LineHeight 17 and 6; the box itself LineHeight and 2).
void TestSkirmishBox()
{
	HINSTANCE const instance = ::GetModuleHandleA(nullptr);
	HWND const dialog = ::CreateWindowExA(0, "Static", "", WS_POPUP, 0, 0, 800, 600, nullptr, nullptr, instance, nullptr);
	HWND const box = ::CreateWindowExA(0, "ComboBox", "", WS_CHILD | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
		59, 109, 150, 120, dialog, nullptr, instance, nullptr);
	Check("set-up: windows", dialog != nullptr && box != nullptr);
	if (dialog == nullptr || box == nullptr) {
		return;
	}
	for (char const * item : {"None", "Easy Enemy", "Medium Enemy", "Hard Enemy"}) {
		::SendMessageA(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item));
	}

	RECT raw{};
	::SendMessageA(box, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&raw));
	RECT own{};
	::GetWindowRect(box, &own);
	RECT made{};
	Platform::Send_Message(box, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<std::intptr_t>(&made));
	Check("probed", Platform::HostDroppedRectShort == 0 || Platform::HostDroppedRectShort == 1);
	bool const shortHost = Platform::HostDroppedRectShort == 1;
	std::printf("host: %s (answer %d rows, box %d, made %d)\n", shortHost ? "leaves the box out" : "as Windows",
		Height(raw), Height(own), Height(made));
	Check("answer: the box and the list, 120 rows (2 either way)", Height(made) >= 118 && Height(made) <= 122);
	Check("answer: from the box's top", made.top == own.top && made.left == own.left);
	Check("answer: the host's, the box added when short",
		Height(made) == Height(raw) + (shortHost ? Height(own) : 0));

	// ScaleControl at the same scale: the box moved to the answer's height
	// and one; then the game's item heights (0x497).
	POINT corner{made.left, made.top};
	::ScreenToClient(dialog, &corner);
	Platform::Move_Window(box, corner.x, corner.y, made.right - made.left + 1, Height(made) + 1, 1);
	::SendMessageA(box, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), 19);
	::SendMessageA(box, CB_SETITEMHEIGHT, 0, 23);

	// CB_SHOWDROPDOWN: the rows the answer holds against the items.
	RECT drop{};
	Platform::Send_Message(box, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<std::intptr_t>(&drop));
	int const itemHeight = static_cast<int>(::SendMessageA(box, CB_GETITEMHEIGHT, 0, 0));
	int const count = static_cast<int>(::SendMessageA(box, CB_GETCOUNT, 0, 0));
	Check("set-up: four items 23 rows high", itemHeight == 23 && count == 4);
	int const rows = itemHeight > 0 ? (Height(drop) - 1) / itemHeight : 0;
	std::printf("drop: %d rows high, %d rows of items\n", Height(drop), rows);
	Check("drop: more rows than items, so all four show unscrolled", rows > count);

	// Off: the host's own answer. A short host gave the old three rows.
	Platform::CorrectHostDroppedRect = false;
	RECT hosts{};
	Platform::Send_Message(box, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<std::intptr_t>(&hosts));
	Platform::CorrectHostDroppedRect = true;
	RECT direct{};
	::SendMessageA(box, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&direct));
	Check("off: the host's answer", Height(hosts) == Height(direct));
	if (shortHost) {
		RECT now{}; // the box as the item heights left it
		::GetWindowRect(box, &now);
		Check("off, a short host: a box's height less", Height(drop) - Height(hosts) == Height(now));
	}

	// Through Send_Dialog_Item_Message too.
	::SetWindowLongA(box, GWL_ID, 0x41A);
	RECT item{};
	Platform::Send_Dialog_Item_Message(dialog, 0x41A, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<std::intptr_t>(&item));
	Check("dialog item: the same answer", Height(item) == Height(drop));

	// Another window's 0x152 is left alone.
	RECT untouched{1, 2, 3, 4};
	Platform::Send_Message(dialog, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<std::intptr_t>(&untouched));
	Check("not a combo box: untouched", untouched.left == 1 && untouched.top == 2 && untouched.right == 3
		&& untouched.bottom == 4);

	::DestroyWindow(box);
	::DestroyWindow(dialog);
}
#endif

void TestSwitches()
{
	Check("on by default", Platform::CorrectHostDroppedRect);
#ifndef _WIN32
	Check("natively: never probed", Platform::HostDroppedRectShort == -1);
#endif
}

} // namespace

int main()
{
	TestSwitches();
#ifdef _WIN32
	TestSkirmishBox();
#endif
	if (failures == 0) {
		std::printf("hostdroppedrect: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
