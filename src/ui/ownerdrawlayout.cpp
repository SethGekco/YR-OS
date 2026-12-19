#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include <cstring>

// The dialogs' layout flags (wave 14a, dialog pass). Each looks the
// window up in OwnerDraw::Dialogs (the bucket walk is inline in the
// executable) and compares the entry's DialogID with a fixed set (a
// switch there); the sets are listed in the executable's order.

int OwnerDrawDialogElement::LayoutBand() const
{
	int band;
	std::memcpy(&band, &Unknown_094[0xB0 - 0x94], sizeof(band));
	return band;
}

void OwnerDrawDialogElement::SetLayoutBand(int band)
{
	std::memcpy(&Unknown_094[0xB0 - 0x94], &band, sizeof(band));
}

namespace {

template<int N>
bool IsOneOf(int id, int const (&set)[N])
{
	for (int value : set) {
		if (id == value) {
			return true;
		}
	}
	return false;
}

int const Band1Dialogs[] = {
	0x10C, 0x94, 0xB6, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xD5, 0xE2, 0x2B5, 0xB7, 0x2B4,
	0x101, 0x129, 0xBC6, 0xBC7, 0x10B, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0xEA,
	0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103, 0xD4, 0x125, 0x122, 0x112, 0xE7, 0x116, 0xC2, 0xC9,
	0x113, 0xFE, 0x10F, 0x11D, 0x11C, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC, 0x10E, 0xFB,
};

int const Band2Dialogs[] = {
	0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B, 0xE1, 0x11E,
	0xC4, 0x130, 0xD0, 0xFC, 0x126,
};

int const ButtonAnimationDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6};
int const TopPanelAnimationDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B, 0x113};
int const MainScreenAnimationDialogs[] = {0x103, 0xBC7};
int const FlagD8Dialogs[] = {0x108, 0xBC6};

} // namespace

// gamemd 0x60C540 OwnerDraw::TrySetDialogLayoutBand1(HWND)
bool OwnerDraw::TrySetDialogLayoutBand1(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr || !IsOneOf(element->DialogID, Band1Dialogs)) { // +0x6C
		return false;
	}
	element->SetLayoutBand(1);         // +0xB0
	element->SetHasOpenAnimation(true); // +0xBD
	return true;
}

// gamemd 0x60C7D0 OwnerDraw::TrySetDialogLayoutBand2(HWND)
bool OwnerDraw::TrySetDialogLayoutBand2(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr || !IsOneOf(element->DialogID, Band2Dialogs)) {
		return false;
	}
	element->SetLayoutBand(2);
	return true;
}

// gamemd 0x60C930 OwnerDraw::UpdateButtonAnimationFlag(HWND)
bool OwnerDraw::UpdateButtonAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, ButtonAnimationDialogs);
	element->SetHasButtonAnimation(has); // +0xD6
	return has;
}

// gamemd 0x60CAF0 OwnerDraw::UpdateTopPanelAnimationFlag(HWND)
bool OwnerDraw::UpdateTopPanelAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, TopPanelAnimationDialogs);
	element->SetHasTopPanelAnimation(has); // +0xD5
	return has;
}

// gamemd 0x60CCC0 OwnerDraw::UpdateMainScreenAnimationFlag(HWND)
bool OwnerDraw::UpdateMainScreenAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, MainScreenAnimationDialogs);
	element->SetHasMainScreenAnimation(has); // +0xD7
	return has;
}

// gamemd 0x60CDB0 OwnerDraw::UpdateFlagD8FromDialogID(HWND)
bool OwnerDraw::UpdateFlagD8FromDialogID(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, FlagD8Dialogs);
	element->SetFlagD8(has); // +0xD8
	return has;
}

// gamemd 0x60D2C0 OwnerDraw::SetDialogID(HWND, int)
void OwnerDraw::SetDialogID(void * window, int dialogID)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->DialogID = dialogID; // +0x6C
	}
}

// gamemd 0x60D320 OwnerDraw::GetDialogID(HWND) (?)
int OwnerDraw::GetDialogID(void * window)
{
	// The lookup of 0xAC1B00 inline (hash function 0xAC1B18); `window` in
	// ECX.
	OwnerDrawDialogElement const * const element = Dialogs.Find(window);
	return element != nullptr ? element->DialogID : 0; // +0x6C
}

#include "platform/dialogcontrol.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"

// The owner-drawn buttons the layout code picks out (wave 14b, upper).
// Every comparison in the three predicates is an equality on the dialog's
// DialogID or the button's control id and every path answers whether the
// pair was matched, so the chains are kept as lists: the shared rules
// (a control on many dialogs) and the switch arms (a dialog's own
// controls), each in the executable's order. Expected answers for every
// pair of listed ids were worked out from the disassembly by a Python
// model (tests/w14u_layoutbuttons_test.cpp).

int OwnerDraw::LayoutButtonCountA = 0; // 0xAC1CAC
int OwnerDraw::LayoutButtonCountB = 0; // 0xAC4894

namespace {

// One arm of a dialog switch: its dialogs and the controls that count on
// them, each list ended by 0 (no dialog or control listed is 0).
struct ButtonArm
{
	int Dialogs[27];
	int Controls[10];
};

template<int N>
bool IsListed(int id, int const (&list)[N])
{
	for (int value : list) {
		if (value == 0) {
			break;
		}
		if (value == id) {
			return true;
		}
	}
	return false;
}

// The first arm listing the dialog decides (no dialog is in two).
template<int N>
bool ArmLists(ButtonArm const (&arms)[N], int dialogId, int controlId)
{
	for (ButtonArm const & arm : arms) {
		if (IsListed(dialogId, arm.Dialogs)) {
			return IsListed(controlId, arm.Controls);
		}
	}
	return false;
}

// The dialog's DialogID (+0x6C), 0 when it is not in Dialogs (the bucket
// walk inline).
int DialogIdOf(void * dialog)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(dialog);
	return element != nullptr ? element->DialogID : 0;
}

// 0x608CD0's shared rules: control 0x694 on these dialogs, 0x71C on the
// next ones and 0x468 on TopPanelAnimationDialogs (the same nine, in the
// same order).
int const ButtonA694Dialogs[] = {
	0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101,
	0x129, 0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6,
	0x103, 0x125, 0xE7, 0x116, 0xC2, 0xC9, 0x11D, 0x11C, 0x114, 0x2BC, 0x113, 0x109, 0x10F, 0x117,
	0xE6, 0xF3, 0xF4, 0x10E, 0x112,
};
int const ButtonA71CDialogs[] = {
	0x94, 0xD8, 0xF5, 0xE2, 0xD5, 0x101, 0x129, 0xD7, 0xBB, 0x100, 0xD6, 0x125, 0x122, 0x112, 0xE7,
	0x116, 0x11D, 0x11C, 0xFE, 0x10F, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC, 0x10E, 0x108, 0xBC6,
	0xBC7,
};

// 0x608CD0's switch. The arms of 0xBD / 0xC9 and of 0x113 end in a
// shared test of 0x5C2 (a jump into the 0x113 arm's tail).
ButtonArm const ButtonAArms[] = {
	{{0xE2}, {0x686, 0x578, 0x55C, 0x683, 0x55F, 0x684}},
	{{0x101}, {0x68E, 0x68D, 0x68F}},
	{{0x129}, {0x745}},
	{{0x100}, {0x689, 0x688, 0x579}},
	{{0x94}, {0x40E}},
	{{0xB7}, {0x40F}},
	{{0x2B4}, {0x6C7}},
	{{0x2B5}, {0x6C8}},
	{{0x105}, {0x6C4, 0x6C2, 0x6C3, 0x6C5}},
	{{0x102}, {0x6EC, 0x5AA, 0x5A8, 0x617}},
	{{0xB5}, {0x522, 0x521, 0x51E, 0x51F, 0x520}},
	{{0xBBA}, {0x522, 0x521}},
	{{0xBBB}, {0x52C, 0x52D}},
	{{0xD5}, {0x5CE, 0x5CD}},
	{{0xFB}, {6, 1}},
	{{0xD8}, {0x6CB}},
	{{0xD7}, {1}},
	{{0xBC, 0xC2}, {0x6EC, 0x588, 0x5AA, 0x5A8, 0x5C2}},
	{{0xBD, 0xC9}, {0x59F, 0x6EC, 0x5A8, 0x5C2}},
	{{0xBB}, {0x6CD, 0x6CC, 0x6CE}},
	{{0xB6}, {0x6C9, 0x712, 0x524}},
	{{0x6B}, {0x583, 0x6C5}},
	{{0xBC6}, {0x6D1, 0x6EC, 0x5A8}},
	{{0x10F, 0x11D}, {0x539, 0x6EC, 0x6EB}},
	{{0x109}, {1, 0x625, 0x53B}},
	{{0x10E, 0x11C}, {0x6E0, 0x6E1, 0x6E2, 0x6E4, 0x771, 0x55F}},
	{{0x114}, {0x687, 0x6EC, 0x6EB, 0x688, 0x7A3}},
	{{0x113}, {0x61F, 0x688, 0x7A3, 0x7A6, 0x689, 0x62D, 0x62B, 0x53D, 0x5C2}},
	{{0x2BC}, {1, 0x63A}},
	{{0x116}, {0x62B, 0x62D, 0x5C2, 0x702, 0x703}},
	{{0xFF}, {0x521, 0x522}},
	{{0x122}, {1}},
	{{0xE7}, {1, 0x576}},
	{{0xFE}, {1}},
	{{0x112, 0xE6, 0xF3, 0xF4}, {1}},
};

// 0x609730's switch.
ButtonArm const ButtonBArms[] = {
	{{0xE2}, {0x3EE}},
	{{0x73, 0x10C, 0x103}, {0x423}},
	{{0x108, 0xBC7}, {0x6D1}},
	{{0x94, 0xB6, 0xA3, 0xD8, 0xBBB, 0xF5, 0xD5, 0x2B5, 0xB7, 0x2B4, 0x101, 0x129, 0xB5, 0xBBA, 0x100,
		 0xB8, 0xD6, 0x125, 0x116, 0x11D, 0x11C, 0x113, 0x109, 0x10F, 0x114, 0x10E},
		{0x686}},
	{{0x102, 0x105, 0x6B, 0xBB, 0x117, 0xBC6}, {0x5C0}},
	{{0xBC, 0xBD, 0xEA, 0xD7, 0xC2, 0xC9, 0x2BC, 0xE7, 0xE6, 0xF3, 0xF4, 0x122, 0x112, 0xFE, 0xFC}, {2}},
	{{0xD4}, {1}},
	{{0xFB}, {7}},
	{{0xFF}, {0x675}},
};

// 0x609E20's switch.
ButtonArm const ButtonCArms[] = {
	{{0x10D}, {0x5C1, 0x5C0}},
	{{0xD9}, {0x5C1, 0x6CA}},
	{{0xA3}, {0x4CF, 0x4D0}},
	{{0x105}, {0x620, 0x621}},
	{{0xF0}, {0x5C0}},
	{{0xCE}, {0x5AE}},
	{{0x120}, {0x5AE, 2}},
	{{0x121}, {0x5AE, 0x5AF, 2}},
	{{0xEA}, {0x640, 0x642, 0x641, 0x643, 0x644, 0x645, 0x646, 0x647}},
	{{0xB8}, {0x531, 0x535}},
	{{0x11F}, {0x5C0}},
	{{0x115}, {0x702, 0x686}},
	{{0xD3}, {2}},
	{{0xCF}, {0x5C2, 2}},
	{{0xC3}, {1, 2}},
	{{0xE1}, {1, 2}},
	{{0x11B, 0x11E}, {0x5C2, 0x686}},
	{{0xC4}, {0x58D, 0x58E}},
	{{0xD0}, {1}},
	{{0xFC}, {1, 2}},
	{{0x126}, {6, 7}},
};

// 0x601360's dialogs.
int const ListedDialogs[] = {
	0x10C, 0x94, 0xB6, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0x101,
	0x129, 0xBC7, 0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0xEA, 0x6B, 0x100, 0x102,
	0xB8, 0xD6, 0x103, 0x11F, 0x125, 0x115, 0x122, 0x112, 0xE7, 0x116, 0xC2, 0xC9, 0x11D, 0x11C,
	0x113, 0xFE, 0x109, 0x10F, 0x117, 0x114, 0xC3, 0x124, 0xE6, 0xF3, 0xF4, 0x2BC, 0x11B, 0x10E,
};

// 0x60A180 and 0x60A250 differ only in the predicate and the counter.
void CountLayoutButton(void * control, bool (*predicate)(void *, void *), int & count)
{
	void * const parent = Platform::Get_Parent(control); // GetParent, 0x7E14EC
	if ((Platform::Get_Window_Long(control, -16) & 0xB) != 0xB) { // GWL_STYLE: BS_OWNERDRAW
		return;
	}
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(control);
	if (element != nullptr && element->ControlType == 0 && predicate(parent, control) // +0x68
		&& Platform::Is_Window_Visible(control) != 0) { // IsWindowVisible, 0x7E14E0
		++count;
	}
}

} // namespace

// gamemd 0x608CD0 OwnerDraw::IsLayoutButtonA(HWND, HWND) (?)
bool OwnerDraw::IsLayoutButtonA(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	if (controlId == 0x694 && IsOneOf(dialogId, ButtonA694Dialogs)) {
		return true;
	}
	if (controlId == 0x71C && IsOneOf(dialogId, ButtonA71CDialogs)) {
		return true;
	}
	if (controlId == 0x468 && IsOneOf(dialogId, TopPanelAnimationDialogs)) {
		return true;
	}
	return ArmLists(ButtonAArms, dialogId, controlId);
}

// gamemd 0x609730 OwnerDraw::IsLayoutButtonB(HWND, HWND) (?)
bool OwnerDraw::IsLayoutButtonB(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	return ArmLists(ButtonBArms, dialogId, controlId);
}

// gamemd 0x609E20 OwnerDraw::IsLayoutButtonC(HWND, HWND) (?)
bool OwnerDraw::IsLayoutButtonC(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	return ArmLists(ButtonCArms, dialogId, controlId);
}

// gamemd 0x601360 OwnerDraw::IsListedDialogID(int) (?)
bool OwnerDraw::IsListedDialogID(int dialogID)
{
	return IsOneOf(dialogID, ListedDialogs);
}

// gamemd 0x60A180 OwnerDraw::CountLayoutButtonA(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::CountLayoutButtonA(void * control, std::intptr_t)
{
	CountLayoutButton(control, &IsLayoutButtonA, LayoutButtonCountA);
	return 1;
}

// gamemd 0x60A250 OwnerDraw::CountLayoutButtonB(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::CountLayoutButtonB(void * control, std::intptr_t)
{
	CountLayoutButton(control, &IsLayoutButtonB, LayoutButtonCountB);
	return 1;
}

#include "session/sessionclass.h"

namespace {

// An owner-drawn button (GWL_STYLE with BS_OWNERDRAW) whose entry is of
// control type 0 (+0x68) and that `predicate` picks out on `parent`.
// 0x60A330 asks for the entry each time again (inline, or through
// Dictionary::FindValue); the answers are the same.
bool IsBandButton(void * parent, void * control, bool (*predicate)(void *, void *))
{
	if ((Platform::Get_Window_Long(control, -16) & 0xB) != 0xB) { // GetWindowLongA, 0x7E1474
		return false;
	}
	OwnerDrawDialogElement * element = nullptr;
	OwnerDraw::Dialogs.FindValue(control, &element); // 0x624760 (or inline with 0x625070)
	return element != nullptr && element->ControlType == 0 && predicate(parent, control);
}

} // namespace

// gamemd 0x60A330 OwnerDraw::ClassifyLayoutBand(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::ClassifyLayoutBand(void * control, std::intptr_t)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(control); // inline
	if (element == nullptr) {
		return 1;
	}
	void * const parent = Platform::Get_Parent(control); // GetParent, 0x7E14EC
	if (!SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
		if (IsBandButton(parent, control, &IsLayoutButtonA) || IsBandButton(parent, control, &IsLayoutButtonB)) {
			element->SetLayoutBand(1); // +0xB0
			return 1;
		}
	}
	// Asked a second time (the first answer is not kept).
	if (SessionClass::Instance.IsInGameFrameActive()) {
		if (IsBandButton(parent, control, &IsLayoutButtonA) || IsBandButton(parent, control, &IsLayoutButtonB)) {
			element->SetLayoutBand(2);
			return 1;
		}
	}
	if (IsLayoutButtonC(parent, control)) { // 0x609E20
		element->SetLayoutBand(3);
	}
	return 1;
}

// The text-reveal settings (wave 14b, upper). The three functions share
// one shape, each comparison an equality on the DialogID or the control
// id: a first test (control 0x694 on ButtonA694Dialogs, or 0x6EC / 0x5A8
// on ButtonAnimationDialogs), then the controls of the main screens
// (MainScreenAnimationDialogs, 0x103 and 0xBC7), then those of the
// FlagD8Dialogs (0x108 and 0xBC6), then control 0x695 on a dialog
// IsListedDialogID knows. The control lists are the same sets in all
// three (each function tests them in an order of its own; the one kept
// is 0x601D20's). Expected values for every pair of listed ids were
// worked out from the disassembly by a Python model
// (tests/w14u_textreveal_test.cpp).

namespace {

// The main screens' controls.
int const MainScreenNarrow[] = {0x6F3, 0x69F, 0x6F6, 0x6EF, 0x6F1, 0x6F0, 0x6F2, 0x733, 0x735, 0x732, 0x3EA};
int const MainScreenRow[] = {0x73C, 0x73D, 0x73E, 0x73F, 0x740};
int const MainScreenWide[] = {
	0x411, 0x412, 0x419, 0x41A, 0x6A3, 0x6A4, 0x6A5, 0x6A7, 0x6A6, 0x6A8, 0x73A, 0x739, 0x73B, 0x738,
};

// The FlagD8Dialogs' controls.
int const FlagD8Narrow[] = {
	0x6D2, 0x3EA, 0x733, 0x71B, 0x732, 0x69D, 0x69F, 0x69E, 0x6A0, 0x78B, 0x5C8, 0x411, 0x412, 0x413,
	0x414, 0x415, 0x416, 0x417, 0x418,
};
int const FlagD8Wide[] = {
	0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420, 0x6A3, 0x6A4, 0x6A9, 0x6AC, 0x6AF, 0x6B2,
	0x6B5, 0x6B8, 0x6A5, 0x6A7, 0x6AA, 0x6AD, 0x6B0, 0x6B3, 0x6B6, 0x6B9, 0x6A6, 0x6A8, 0x6AB, 0x6AE,
	0x6B1, 0x6B4, 0x6B7, 0x6BA, 0x70A, 0x70B, 0x70C, 0x70D, 0x70E, 0x70F, 0x710, 0x711,
};

// The first test of all three.
bool IsRevealTabControl(int dialogId, int controlId)
{
	return (controlId == 0x694 && IsOneOf(dialogId, ButtonA694Dialogs))
		|| ((controlId == 0x6EC || controlId == 0x5A8) && IsOneOf(dialogId, ButtonAnimationDialogs));
}

} // namespace

// gamemd 0x600CA0 OwnerDraw::GetTextRevealDelay(HWND, HWND) (?)
int OwnerDraw::GetTextRevealDelay(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	if (IsRevealTabControl(dialogId, controlId)) {
		return 30;
	}
	if (IsOneOf(dialogId, MainScreenAnimationDialogs)) {
		if (controlId == 0x6F4) {
			return 15;
		}
		if (IsOneOf(controlId, MainScreenNarrow) || IsOneOf(controlId, MainScreenRow)) {
			return 30;
		}
		if (IsOneOf(controlId, MainScreenWide)) {
			return 60;
		}
	}
	if (IsOneOf(dialogId, FlagD8Dialogs)) {
		if (IsOneOf(controlId, FlagD8Narrow)) {
			return 30;
		}
		if (IsOneOf(controlId, FlagD8Wide)) {
			return 60;
		}
	}
	// Quirk: 0x601360 is asked about the dialog and its answer not used.
	static_cast<void>(IsListedDialogID(dialogId));
	return 15;
}

// gamemd 0x6015E0 OwnerDraw::GetTextRevealStep(HWND, HWND) (?)
int OwnerDraw::GetTextRevealStep(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	if (IsRevealTabControl(dialogId, controlId)) {
		return 1;
	}
	if (IsOneOf(dialogId, MainScreenAnimationDialogs)) {
		if (controlId == 0x6F4) {
			return 3;
		}
		if (IsOneOf(controlId, MainScreenNarrow) || IsOneOf(controlId, MainScreenRow) || controlId == 0x736
			|| controlId == 0x737 || IsOneOf(controlId, MainScreenWide)) {
			return 1;
		}
	}
	if (IsOneOf(dialogId, FlagD8Dialogs) && (IsOneOf(controlId, FlagD8Narrow) || IsOneOf(controlId, FlagD8Wide))) {
		return 1;
	}
	return IsListedDialogID(dialogId) && controlId == 0x695 ? 3 : 1; // 0x601360
}

// gamemd 0x601D20 OwnerDraw::GetColorAdjust(HWND, HWND) (?)
int OwnerDraw::GetColorAdjust(void * dialog, void * control)
{
	int const dialogId = DialogIdOf(dialog);
	int const controlId = Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID
	if (IsRevealTabControl(dialogId, controlId)) {
		return 8;
	}
	if (IsOneOf(dialogId, MainScreenAnimationDialogs)) {
		if (controlId == 0x6F4) {
			return 0x10;
		}
		if (IsOneOf(controlId, MainScreenNarrow)) {
			return 8;
		}
		if (IsOneOf(controlId, MainScreenRow)) {
			return 0x10;
		}
		if (IsOneOf(controlId, MainScreenWide)) {
			return 0x20;
		}
	}
	if (IsOneOf(dialogId, FlagD8Dialogs)) {
		if (IsOneOf(controlId, FlagD8Narrow)) {
			return 0x20;
		}
		if (IsOneOf(controlId, FlagD8Wide)) {
			return 0x40;
		}
	}
	return IsListedDialogID(dialogId) && controlId == 0x695 ? 0x10 : 8; // 0x601360
}
