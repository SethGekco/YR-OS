#include "platform/systemcall.h"
#include "ui/ui.h"

#include "game/game.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "library/alpha3.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/gamma2campaign.h"
#include "library/library.h"
#include "platform/keyboard.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "shell/gamewindow.h"
#include "sidebar/sidebarclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

// The static constructor builds the empty list (vtable 0x7EEC8C; no items,
// IsInitialized set, growth 10); its atexit destructor is 0x5D4C90.
// gamemd 0x5D4C50 UI::ModelessDialogs initializer (?)
// gamemd 0x5D4C90 UI::ModelessDialogs exit routine (?)
DynamicVectorClass<void *> UI::ModelessDialogs;
void * UI::ResourceModule = nullptr; // 0x89F974
UI::DialogStackEntry UI::DialogStack[66];   // 0xB72D28
int UI::DialogCount = 0;                    // 0xB72F50
void * UI::TopDialog = nullptr;             // 0xB72F44
int UI::TopDialogValue = 0;                 // 0xB72F48

// gamemd 0x4A3B40 UI::GetResource(LPCTSTR, LPCTSTR)
void * UI::GetResource(char const * name, char const * type)
{
	// and ecx, 0xFFFF: the name becomes MAKEINTRESOURCE of its low word.
	auto const id = reinterpret_cast<char const *>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
	void * const resource = Platform::Find_Resource(ResourceModule, id, type); // 0x7E122C
	if (resource == nullptr) {
		return nullptr;
	}
	void * const loaded = Platform::Load_Resource(ResourceModule, resource); // 0x7E1230
	if (loaded == nullptr) {
		return nullptr;
	}
	void * const locked = Platform::Lock_Resource(loaded); // 0x7E1228
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 (1.06): the campaign menu with its third button
		// (a dialog template, RT_DIALOG).
		if (reinterpret_cast<std::uintptr_t>(type) == 5) {
			int const dialog = static_cast<int>(reinterpret_cast<std::uintptr_t>(id));
			void const * own = Library::Alpha3::Dialog_Template(dialog, locked);
			// Alpha5 ShowTechLevelSlider (1.08): the skirmish menu with its
			// tech level row.
			if (own == nullptr) {
				own = Library::Alpha5::Dialog_Template(dialog, locked);
			}
			// Alpha7 [UISettings] (CE): the multi-engineer box, the hidden
			// buttons, on the template so far.
			if (void const * const later = Library::Alpha7::Dialog_Template(dialog, own != nullptr ? own : locked)) {
				own = later;
			}
			// Gamma1 random maps (0.1): the 'Place Urban Areas' box.
			if (void const * const later = Library::Gamma1::Dialog_Template(dialog, own != nullptr ? own : locked)) {
				own = later;
			}
			// Gamma2 campaign buttons and list (0.2): the campaign menu's
			// buttons placed, added or gone, the list's summary.
			if (void const * const later = Library::Gamma2::Campaign_Template(dialog, own != nullptr ? own : locked)) {
				own = later;
			}
			if (own != nullptr) {
				return const_cast<void *>(own);
			}
		}
	}
	return locked;
}

// gamemd 0x622800 UI::FocusOnWindow(HWND)
void UI::FocusOnWindow(void * window)
{
	Platform::Show_Window(window, 1);        // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Foreground_Window(window); // 0x7E14D0
	// FIX UIFocusNoInputManager: the executable calls the input manager
	// (0x87F770) unchecked, through null without one (here and in every
	// dialog runner that pumps the same way); this skips the call then.
	if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
}

// gamemd 0x777060 UI::CenterWindow(HWND)
void UI::CenterWindow(void * window)
{
	auto * const owner = reinterpret_cast<void *>(Platform::Get_Window_Long(window, -8)); // 0x7E1474; GWL_HWNDPARENT
	if (owner != nullptr) {
		Game::CenterWindowIn(window, owner); // 0x777080
	}
}

namespace {

char const HelpFile[] = "SUN.HLP"; // 0x849E2C

} // namespace

// gamemd 0x776880 UI::Help_Popup(HELPINFO *) (?)
void UI::Help_Popup(void const * info)
{
	// HELPINFO: cbSize, iContextType, iCtrlId, then hItemHandle at +0x0C
	// (a 32-bit handle in the executable's structure).
	std::uint32_t handle = 0;
	std::memcpy(&handle, static_cast<unsigned char const *>(info) + 0x0C, sizeof handle);
	void * const item = reinterpret_cast<void *>(static_cast<std::uintptr_t>(handle));
	Platform::Win_Help(item, HelpFile, 8, Platform::Get_Window_Context_Help_Id(item)); // 0x7E1434 HELP_WM_HELP; 0x7E1430
}

// gamemd 0x7768A0 UI::Help_Context_Menu(HWND) (?)
void UI::Help_Context_Menu(void * window)
{
	// The HELP_CONTEXTMENU array: the control id and its help id, then two
	// zero words ending the list.
	std::uint32_t ids[4] = {0, 0, 0, 0};
	ids[0] = static_cast<std::uint32_t>(Platform::Get_Window_Long(window, -12)); // 0x7E1474; GWL_ID
	ids[1] = Platform::Get_Window_Context_Help_Id(window); // 0x7E1430
	Platform::Win_Help(window, HelpFile, 10, reinterpret_cast<std::uintptr_t>(ids)); // 0x7E1434 HELP_CONTEXTMENU
}

// gamemd 0x5D4E70 UI::AddModelessDialog(HWND) (?)
void UI::AddModelessDialog(void * window)
{
	ModelessDialogs.AddItem(window);
}

// gamemd 0x5D4ED0 UI::RemoveModelessDialog(HWND)
void UI::RemoveModelessDialog(void * window)
{
	int const index = ModelessDialogs.FindItemIndex(window); // through the vtable (slot 4)
	if (index != -1) {
		ModelessDialogs.RemoveItem(index);
	}
}

// gamemd 0x775690 UI::GetDisplayRect(HWND, LPRECT)
int UI::GetDisplayRect(void * window, LTRBStruct * rect)
{
	int const found = Platform::Get_Window_Rect(window, rect); // 0x7E13BC
	if (found == 0) {
		return 0;
	}
	LTRBStruct client; // what the stack held
	if constexpr (Fixes::Enabled) {
		// FIX UIDisplayRectOrigin: the executable reads its stack (garbage
		// C++ cannot reproduce) for the origin when GetClientRect fails;
		// this makes it (0, 0).
		client = LTRBStruct{};
	}
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	// ClientToScreen on the rectangle's address: its first corner only.
	Point2D origin{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &origin); // 0x7E14B8
	rect->Left -= origin.X;
	rect->Right -= origin.X;
	rect->Top -= origin.Y;
	rect->Bottom -= origin.Y;
	return found;
}

// gamemd 0x623840 UI::ClearComboBox(HWND) (?)
int UI::ClearComboBox(void * window)
{
	// Quirk kept: CB_ERR (-1) counts as 0xFFFFFFFF items to delete.
	auto count = static_cast<unsigned>(Platform::Send_Message(window, 0x146, 0, 0)); // 0x7E14A4; CB_GETCOUNT
	while (count != 0) {
		--count;
		Platform::Send_Message(window, 0x144, count, 0); // CB_DELETESTRING
	}
	return 0;
}

// gamemd 0x623E00 UI::ClearListBox(HWND) (?)
int UI::ClearListBox(void * window)
{
	// Quirk kept: LB_ERR (-1) counts as 0xFFFFFFFF items to delete.
	auto count = static_cast<unsigned>(Platform::Send_Message(window, 0x18B, 0, 0)); // 0x7E14A4; LB_GETCOUNT
	while (count != 0) {
		--count;
		Platform::Send_Message(window, 0x182, count, 0); // LB_DELETESTRING
	}
	return 0;
}

// gamemd 0x623310 UI::SetDialogStatus(HWND, wchar_t const *) (?)
void UI::SetDialogStatus(void * dialog, WideChar const * text)
{
	void * const control = Platform::Get_Dialog_Item(dialog, 0x5B0); // 0x7E14A8
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	Platform::Update_Window(dialog); // 0x7E146C
}

// gamemd 0x775B10 UI::GetTopDialog() (?)
void * UI::GetTopDialog()
{
	return TopDialog; // 0xB72F44
}

int UI::DialogResult = 0; // 0xB72F4C

// gamemd 0x775B20 UI::GetTopDialogValue() (?)
int UI::GetTopDialogValue()
{
	return TopDialogValue; // 0xB72F48
}

// gamemd 0x775B30 UI::GetDialogResult() (?)
int UI::GetDialogResult()
{
	return DialogResult; // 0xB72F4C
}

// gamemd 0x775910 UI::IsDialog(HWND) (?)
bool UI::IsDialog(void * window)
{
	for (int i = 0; i < DialogCount; ++i) { // 0xB72F50
		if (DialogStack[i].Window == window) { // 0xB72D28
			return true;
		}
	}
	return false;
}

// gamemd 0x775970 UI::GetDialogAbove(HWND) (?)
void * UI::GetDialogAbove(void * window)
{
	for (int i = 0; i < DialogCount; ++i) { // the count read each round
		if (window == DialogStack[i].Window && i < DialogCount - 1) {
			return DialogStack[i + 1].Window; // 0xB72D30
		}
	}
	return nullptr;
}

// gamemd 0x775940 UI::FindDialog(int) (?)
void * UI::FindDialog(int value)
{
	for (int i = DialogCount - 1; i >= 0; --i) { // 0xB72F50
		if (DialogStack[i].Value == value) { // 0xB72D2C
			return DialogStack[i].Window;
		}
	}
	return nullptr;
}

// gamemd 0x7757E0 UI::CloseDialog(HWND, int) (?)
bool UI::CloseDialog(void * window, int result)
{
	int const count = DialogCount; // 0xB72F50
	if (window == nullptr) {
		if (count == 0) {
			return false;
		}
		window = DialogStack[count - 1].Window; // 0xB72D20 + count * 8
		if (window == nullptr) {
			return false;
		}
	}
	int index = 0;
	while (index < count && DialogStack[index].Window != window) {
		++index;
	}
	if (index >= count) {
		return false; // (the test for -1 after the search never holds)
	}
	OwnerDraw::FadeDialog(window); // 0x608070; its answer unused
	for (int i = DialogCount - 1; i >= index; --i) { // the count read again
		RemoveModelessDialog(DialogStack[i].Window); // 0x5D4ED0
		Platform::Destroy_Window(DialogStack[i].Window); // 0x7E13F4
		--Unsorted::WSDialogCount; // 0xA8ED8C
	}
	DialogCount = index;
	if (index == 0) {
		TopDialog = nullptr; // 0xB72F44
		TopDialogValue = 0;  // 0xB72F48
		Platform::Set_Focus(Game::hWnd); // 0x7E13CC; 0xB73550
		DialogResult = result; // 0xB72F4C
		return true;
	}
	void * const top = DialogStack[index - 1].Window;
	int const value = DialogStack[index - 1].Value;
	Platform::Set_Foreground_Window(top); // 0x7E14D0
	Platform::Invalidate_Rect(top, nullptr, 0); // 0x7E149C
	Platform::Update_Window(top); // 0x7E146C
	TopDialog = top;
	TopDialogValue = value;
	Platform::Set_Focus(top);
	Platform::Send_Message(TopDialog, 0x4B0, 0, 0); // 0x7E14A4; TopDialog read again
	DialogResult = result;
	return true;
}

// gamemd 0x7759B0 UI::GetDialogBelow(HWND) (?)
void * UI::GetDialogBelow(void * window)
{
	for (int i = DialogCount - 1; i >= 0; --i) { // 0xB72F50
		// A match at the bottom does not end the search (quirk kept); none
		// below it can match, so the answer is null.
		if (DialogStack[i].Window == window && i > 0) {
			return DialogStack[i - 1].Window;
		}
	}
	return nullptr;
}

// gamemd 0x775700 UI::OpenDialog(HINSTANCE, int, HWND, DLGPROC, BOOL) (?)
void * UI::OpenDialog(void * instance, int id, void * parent, Platform::DialogProc proc, bool show)
{
	// The entry is the one at the count as it was on entry.
	int const index = DialogCount; // 0xB72F50
	DialogStack[index] = DialogStackEntry{}; // 0xB72D28
	void const * const dialogTemplate = GetResource(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id)),
		reinterpret_cast<char const *>(static_cast<std::uintptr_t>(5))); // 0x4A3B40; RT_DIALOG
	if (dialogTemplate == nullptr) {
		return nullptr;
	}
	++DialogCount;
	void * const dialog = Platform::Create_Dialog_Indirect(instance, dialogTemplate, parent, proc, 0); // 0x7E1450
	if (dialog == nullptr) {
		--DialogCount; // read again
		return nullptr;
	}
	++Unsorted::WSDialogCount; // 0xA8ED8C
	AddModelessDialog(dialog); // 0x5D4E70
	Platform::Enum_Child_Windows(dialog, &OwnerDraw::ScaleControl, 1); // 0x7E14E4; 0x775BC0
	OwnerDraw::ScaleControl(dialog, 0);
	DialogStack[index].Window = dialog;
	DialogStack[index].Value = id;
	if (show) {
		Platform::Show_Window(dialog, 1); // 0x7E1498; SW_SHOWNORMAL
	}
	Platform::Set_Foreground_Window(dialog); // 0x7E14D0
	Platform::Set_Focus(dialog);             // 0x7E13CC
	TopDialog = dialog; // 0xB72F44
	TopDialogValue = id; // 0xB72F48
	return dialog;
}

namespace {

// The element of `window` in OwnerDraw::Dialogs (FindValue 0x624760 on
// 0xAC1B00), null when it has none.
OwnerDrawDialogElement * Element_Of(void * window)
{
	OwnerDrawDialogElement * element = nullptr;
	OwnerDraw::Dialogs.FindValue(window, &element);
	return element;
}

bool Is_One_Of(int value, std::initializer_list<int> list)
{
	for (int const item : list) {
		if (value == item) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x622820 UI::RegisterWindow(HWND, LPARAM)
void UI::RegisterWindow(void * window, int id)
{
	RegisterComboDropAndNewEditClasses(); // 0x60D450
	OwnerDraw::PositionedDialog = window; // 0xAC48A8
	// OwnerDraw::PrepareDialogChildControls(window, 0) inlined.
	Platform::Enum_Child_Windows(window, &OwnerDraw::SetNeedsControlImage, 1); // 0x7E14E4; 0x60F760
	OwnerDraw::SetNeedsControlImage(window, 1);
	Platform::Enum_Child_Windows(window, &OwnerDraw::ReplaceEditWithListboxProc, 1); // 0x60F320
	Platform::Enum_Child_Windows(window, &OwnerDraw::RegisterChildControlProc, 0); // 0x60F9A0
	OwnerDraw::RegisterChildControlProc(window, 0);
	Platform::Enum_Child_Windows(window, &OwnerDraw::SetNeedsControlImage, 0);
	OwnerDraw::SetNeedsControlImage(window, 0);
	OwnerDraw::ScaleControls(window); // 0x775BA0

	if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		element->DialogID = id; // +0x6C
	}
	if (!SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		OwnerDraw::LoadNotInGameResources(window); // 0x60CF00
	}
	// The element is looked up again for each flag.
	if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		element->SetHasTopPanelAnimation(
			Is_One_Of(element->DialogID, {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B, 0x113})); // +0xD5
	}
	if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		element->SetHasButtonAnimation(Is_One_Of(element->DialogID, {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6})); // +0xD6
	}
	if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		element->SetHasMainScreenAnimation(Is_One_Of(element->DialogID, {0x103, 0xBC7})); // +0xD7
	}
	if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		element->SetFlagD8(Is_One_Of(element->DialogID, {0x108, 0xBC6})); // +0xD8
	}
	Platform::Enum_Child_Windows(window, &OwnerDraw::InitCompactDialogControlsProc, 0); // 0x60AAB0
	if (OwnerDraw::TrySetDialogLayoutBand1(window)) { // 0x60C540
		// UpdateControlPosition inlined, from the executable's 640 x 480
		// (the words at 0x7F5BE0 and 0x7F5BEC).
		OwnerDrawLayoutSize base{640, 480};
		OwnerDraw::UpdateControlPosition(window, &base);
	} else if (OwnerDrawDialogElement * const element = Element_Of(window)) {
		if (Is_One_Of(element->DialogID, {0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B,
				0xE1, 0x11E, 0xC4, 0x130, 0xD0, 0xFC, 0x126})) {
			element->SetLayoutBand(2); // +0xB0
		}
	}
	Platform::Enum_Child_Windows(window, &OwnerDraw::ClassifyLayoutBand, 0);               // 0x60A330
	Platform::Enum_Child_Windows(window, &OwnerDraw::ResetControlDrawModeAndTimerProc, 0); // 0x60A5B0
	CenterWindow(window); // 0x777060
}

// gamemd 0x622650 UI::BeginDialog(LPCTSTR, Callback, DWORD)
void * UI::BeginDialog(char const * name, Platform::DialogProc proc, std::intptr_t param)
{
	unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
	void const * const dialogTemplate = GetResource(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id)),
		reinterpret_cast<char const *>(static_cast<std::uintptr_t>(5))); // 0x4A3B40; RT_DIALOG
	if (dialogTemplate == nullptr) {
		return nullptr;
	}
	// The entry is taken (and cleared) before the dialog is made.
	int const index = DialogCount; // 0xB72F50
	++DialogCount;
	DialogStack[index] = DialogStackEntry{}; // 0xB72D28
	// What WM_INITDIALOG's lParam points at: the id as a word, then
	// `param`. The word between is not written in the original (whatever
	// the stack held); 0 here. Packed so that `param` (pointer-sized on
	// the host) stays at +4.
#pragma pack(push, 4)
	struct InitData
	{
		unsigned short Id;
		unsigned short Unset;
		std::intptr_t Param;
	} init{static_cast<unsigned short>(id), 0, param};
#pragma pack(pop)
	static_assert(offsetof(InitData, Param) == 4);
	void * const dialog = Platform::Create_Dialog_Indirect(Game::hInstance, dialogTemplate, Game::hWnd, proc,
		reinterpret_cast<std::intptr_t>(&init)); // 0x7E1450; 0xB732F0, 0xB73550
	if (dialog == nullptr) {
		--DialogCount; // read again
		return nullptr;
	}
	DialogStack[index].Window = dialog;
	DialogStack[index].Value = static_cast<int>(id);
	AddModelessDialog(dialog); // 0x5D4E70
	TopDialog = dialog;                    // 0xB72F44
	TopDialogValue = static_cast<int>(id); // 0xB72F48
	return dialog;
}

// gamemd 0x622720 UI::EndDialog(HWND)
void UI::EndDialog(void * window)
{
	if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770 (see FIX UIFocusNoInputManager)
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
	OwnerDraw::FadeDialog(window); // 0x608070; its answer unused
	Platform::Destroy_Window(window); // 0x7E13F4
	int const count = DialogCount; // 0xB72F50
	if (count <= 0) {
		return;
	}
	int index = 0;
	while (DialogStack[index].Window != window) {
		++index;
		if (index >= count) {
			return;
		}
	}
	// memcpy (0x7CA090, which copies overlapping blocks as memmove does) of
	// the entries above it one place down; the top entry is cleared.
	std::memmove(&DialogStack[index], &DialogStack[index + 1],
		static_cast<std::size_t>(count - (index + 1)) * sizeof(DialogStackEntry));
	DialogStack[DialogCount - 1] = DialogStackEntry{};
	--DialogCount;
	if (DialogCount > 0) {
		TopDialog = DialogStack[DialogCount - 1].Window;
		TopDialogValue = DialogStack[DialogCount - 1].Value;
		Platform::Set_Foreground_Window(TopDialog); // 0x7E14D0
		Platform::Set_Focus(TopDialog);             // 0x7E13CC; TopDialog read again
		return;
	}
	TopDialog = nullptr;
	TopDialogValue = 0;
	Platform::Set_Foreground_Window(Game::hWnd); // 0xB73550
	Platform::Set_Focus(Game::hWnd);
}

// gamemd 0x623230 UI::BeginStatusDialog(wchar_t const *, wchar_t const *, bool *) (?)
void * UI::BeginStatusDialog(WideChar const * text, WideChar const * button, bool * cancelled)
{
	void * const dialog = BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xF0)),
		&StatusDialogProc, 0); // 0x622650; the procedure at 0x6232B0
	if (dialog == nullptr) {
		return nullptr;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(cancelled)); // 0x7E1470; DWL_USER
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B0), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	if (button != nullptr) {
		void * const control = Platform::Get_Dialog_Item(dialog, 0x5C0);
		Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(button));
		Platform::Enable_Window(control, 1); // 0x7E14A0
		Platform::Show_Window(control, 5);   // 0x7E1498; SW_SHOW
	}
	return dialog;
}

// gamemd 0x6241F0 UI::RunDialog(LPCTSTR, Callback, OwnerDraw::DialogControl *) (?)
int UI::RunDialog(char const * name, Platform::DialogProc proc, OwnerDraw::DialogControl * control)
{
	void * const dialog = BeginDialog(name, proc, reinterpret_cast<std::intptr_t>(control)); // 0x622650
	if (dialog == nullptr) {
		control->End(nullptr, 0); // slot 1
		return 0;
	}
	Platform::Show_Window(dialog, 1);        // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Foreground_Window(dialog); // 0x7E14D0
	if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770 (see FIX UIFocusNoInputManager)
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
	if (!control->IsDone()) { // slot 2
		while (!control->ShouldStop()) { // slot 4
			Message_Pump(); // 0x5D4D50
			SessionClass const & session = SessionClass::Instance;
			int const mode = session.GameMode; // 0xA8B238
			if (mode == 0 || mode == 5 || session.InLobby || session.Suspended != 0) { // 0xA8D60E, 0xA8DAB4
				Game::CallBack(); // 0x48D080
			} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
				break;
			}
			Refresh_Dialog_Frame(false); // 0x532100
			if (control->IsDone()) {
				break;
			}
		}
	}
	EndDialog(dialog);           // 0x622720
	return control->GetResult(); // slot 3
}

// gamemd 0x623120 UI::Updated()
bool UI::Updated()
{
	Message_Pump(); // 0x5D4D50
	SessionClass const & session = SessionClass::Instance;
	int const mode = session.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5 || session.InLobby || session.Suspended != 0) { // 0xA8D60E, 0xA8DAB4
		Game::CallBack(); // 0x48D080
	} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
		return true;
	}
	return false;
}

// gamemd 0x6232B0 UI::StatusDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK UI::StatusDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	if (message == 0x111 && wParam == 0x5C0) { // WM_COMMAND, the whole wParam
		auto * const cancelled = reinterpret_cast<bool *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
		if (cancelled != nullptr) {
			// The input manager unchecked, as in FocusOnWindow (see FIX
			// UIFocusNoInputManager).
			if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770
				InputManagerClass::Instance->Put_Element(0x1B); // 0x54F1C0; Escape
			}
			*cancelled = true;
		}
	}
	return 0;
}

// gamemd 0x622B50 UI::StandardWndProc(HWND, UINT, WPARAM, LPARAM)
std::intptr_t UI::StandardWndProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	// A __fastcall: the window in ECX, the message in EDX, wParam and lParam
	// on the stack. No message reads wParam.
	static_cast<void>(wParam);
	switch (message) {
	case 0x2: // WM_DESTROY
		RemoveModelessDialog(window); // 0x5D4ED0
		--Unsorted::WSDialogCount;    // 0xA8ED8C
		Platform::Set_Focus(Game::hWnd); // 0x7E13CC; 0xB73550
		return 0;

	case 0xF: { // WM_PAINT
		// The lookup of 0xAC1B00 inline (its KeyHash, 0x625070).
		OwnerDrawDialogElement * const element = OwnerDraw::Dialogs.Find(window);
		if (element == nullptr) {
			return 0;
		}
		if (element->SkipDraw()) { // +0xBC
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
			return 1;
		}
		OwnerDraw::Paint(window); // 0x621E90
		OwnerDrawDialogElement * fading = nullptr;
		OwnerDraw::Dialogs.FindValue(window, &fading); // 0x624760
		if (fading != nullptr && fading->HasFadeAnimation()) { // +0xBE
			void * const control = Platform::Get_Dialog_Item(window, 0x71A); // 0x7E14A8
			if (control != nullptr) {
				Platform::Send_Message(control, 0x4E2, 0, 0); // 0x7E14A4
			}
			OwnerDraw::DrawCampaignMenuTransition(window, false); // 0x6071E0
			// FIX UIPaintFadeStale: the executable clears the flag through
			// the element it found before the transition (+0xBE), stale
			// when the transition let the element go; this clears it only
			// while the element is still the window's.
			if (!Fixes::Enabled || OwnerDraw::Dialogs.Find(window) == fading) {
				fading->SetHasFadeAnimation(false); // +0xBE
			}
		}
		Platform::Validate_Rect(window, nullptr);
		return 0;
	}

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x84: { // WM_NCHITTEST: the tooltip's text for the control under the mouse
		void * const tooltip = Platform::Get_Dialog_Item(window, 0x695); // 0x7E14A8
		if (tooltip == nullptr) {
			return 0;
		}
		// Quirk kept: the coordinates unsigned (LOWORD, HIWORD), the point
		// taken from the window's corner (not its client area's).
		auto const packed = static_cast<std::uint32_t>(lParam);
		std::uint32_t const x = packed & 0xFFFF;
		std::uint32_t const y = packed >> 16;
		LTRBStruct rect; // what the stack held
		if constexpr (Fixes::Enabled) {
			// FIX UITooltipRectUnset: the executable reads its stack (garbage
			// C++ cannot reproduce) when GetWindowRect fails; this makes the
			// rectangle zero.
			rect = LTRBStruct{};
		}
		Platform::Get_Window_Rect(window, &rect); // 0x7E13BC
		WideWstring text; // 0x7B66C0
		Point2D const point{static_cast<int>(x) - rect.Left, static_cast<int>(y) - rect.Top};
		void * const control = Platform::Child_Window_From_Point(window, point, 1); // 0x7E13B8; CWP_SKIPINVISIBLE
		if (control != nullptr) {
			auto const position = static_cast<std::intptr_t>(y << 16 | x);
			auto const value = static_cast<int>(Platform::Send_Message(control, 0x4E8, 0, position));
			text = OwnerDraw::GetTooltipText(window, control, value); // 0x603F00; 0x7B6720, 0x7B68E0
			if (text.PeekBuffer()[0] == 0) { // wcscmp against u"" (0x7CA5D3; 0x887734)
				// GetTooltipText inline, the value -1.
				OwnerDraw::TooltipTextRequest request;
				request.Control = control;
				request.Value = -1;
				Platform::Send_Message(window, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
				text = WideWstring(request.Text);
				if (text.PeekBuffer()[0] == 0) {
					char const * const label = OwnerDraw::GetTooltipStringLabel(window, control); // 0x6040B0
					WideChar const * const found = label != nullptr
						? StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\ownrdraw.cpp", 0x7A5) // 0x734E60; 0x833730
						: u"";
					text = WideWstring(found); // 0x7B66D0
				}
			}
		}
		Platform::Send_Message(tooltip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7B7140
		return 0;
	}

	case 0x110: { // WM_INITDIALOG
		++Unsorted::WSDialogCount; // 0xA8ED8C
		if (lParam != 0) {
			// lParam points at the dialog's id (a word).
			int const dialogID = *reinterpret_cast<std::uint16_t const *>(lParam);
			RegisterComboDropAndNewEditClasses(); // 0x60D450
			OwnerDraw::PositionedDialog = window; // 0xAC48A8
			Platform::Enum_Child_Windows(window, &OwnerDraw::SetNeedsControlImage, 1); // 0x7E14E4; 0x60F760
			OwnerDraw::SetNeedsControlImage(window, 1);
			Platform::Enum_Child_Windows(window, &OwnerDraw::ReplaceEditWithListboxProc, 1); // 0x60F320
			Platform::Enum_Child_Windows(window, &OwnerDraw::RegisterChildControlProc, 0); // 0x60F9A0
			OwnerDraw::RegisterChildControlProc(window, 0);
			Platform::Enum_Child_Windows(window, &OwnerDraw::SetNeedsControlImage, 0);
			OwnerDraw::SetNeedsControlImage(window, 0);
			OwnerDraw::ScaleControls(window); // 0x775BA0
			OwnerDraw::SetDialogID(window, dialogID); // 0x60D2C0
		} else {
			OwnerDraw::PrepareDialogChildControls(window, 0); // 0x60F4B0
			OwnerDraw::ScaleControls(window);
			OwnerDrawDialogElement * element = nullptr;
			OwnerDraw::Dialogs.FindValue(window, &element); // 0x624760
			if (element != nullptr) {
				element->DialogID = 0; // +0x6C
			}
		}
		if (!SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
			OwnerDraw::LoadNotInGameResources(window); // 0x60CF00
		}
		OwnerDraw::UpdateTopPanelAnimationFlag(window);   // 0x60CAF0
		OwnerDraw::UpdateButtonAnimationFlag(window);     // 0x60C930
		OwnerDraw::UpdateMainScreenAnimationFlag(window); // 0x60CCC0
		OwnerDraw::UpdateFlagD8FromDialogID(window);      // 0x60CDB0
		Platform::Enum_Child_Windows(window, &OwnerDraw::InitCompactDialogControlsProc, 0); // 0x60AAB0
		if (OwnerDraw::TrySetDialogLayoutBand1(window)) { // 0x60C540
			OwnerDrawLayoutSize size{0x280, 0x1E0}; // 0x7F5BE0, 0x7F5BEC
			OwnerDraw::UpdateControlPosition(window, &size); // 0x60C4A0
		} else {
			OwnerDraw::TrySetDialogLayoutBand2(window); // 0x60C7D0
		}
		Platform::Enum_Child_Windows(window, &OwnerDraw::ClassifyLayoutBand, 0); // 0x60A330
		Platform::Enum_Child_Windows(window, &OwnerDraw::ResetControlDrawModeAndTimerProc, 0); // 0x60A5B0
		CenterWindow(window); // 0x777060
		Platform::Set_Focus(window);
		return 0;
	}

	case 0x497:
		Platform::Send_Message(window, 0x4A9, reinterpret_cast<std::uintptr_t>(window), 1);
		return 0;

	case 0x4EC:
		Platform::Enum_Child_Windows(window, &OwnerDraw::SendTransitionCompleteToCustomTextChildProc, 0); // 0x60AA60
		return 0;

	default:
		break;
	}
	if (message >= 0x132 && message <= 0x138) { // WM_CTLCOLORMSGBOX .. WM_CTLCOLORSTATIC
		return reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(4)); // 0x7E1094; BLACK_BRUSH
	}
	return 0;
}

namespace {

// swprintf (0x7CA564) into the caller's buffer, which the executable does
// not bound; the longest text it can be given here (four names of 31 bytes
// and three "+") fits 128 units with the NUL.
void FormatKeyName(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 128, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x61EF70 UI::GetKeyboardKeyString(unsigned short, wchar_t *)
void UI::GetKeyboardKeyString(unsigned short key, WideChar * buffer)
{
	char name[32] = {}; // +0x1C on the stack; uninitialized in the original
	char text[500];     // +0x3C
	text[0] = '\0';
	*buffer = 0;
	if ((key & 0x800) != 0) {
		return;
	}
	// One name appended: GetKeyNameTextA (0x7E1454) of the scan code
	// MapVirtualKeyA (0x7E13E8) gives for `virtualKey`, in bits 16-23, with
	// bit 0 (a repeat count of 1) and bit 25 set.
	auto const append = [&](unsigned virtualKey) {
		unsigned const scan = Platform::Keyboard_MapVirtualKey(virtualKey, 0);
		Platform::Keyboard_GetKeyNameText(static_cast<long>((scan << 16) | 0x2000001), name, 32);
		std::strcat(text, name);
	};
	if ((key & 0x400) != 0) {
		append(0x12); // VK_MENU
		std::strcat(text, "+"); // 0x835A34
	}
	if ((key & 0x200) != 0) {
		append(0x11); // VK_CONTROL
		std::strcat(text, "+");
	}
	if ((key & 0x100) != 0) {
		append(0x10); // VK_SHIFT
		std::strcat(text, "+");
	}
	append(key & 0xFF);
	FormatKeyName(buffer, u"%hs", text); // 0x835874 L"%hs"
}

namespace {

// The movie names at 0x825CE0 and 0x825CE8 (the executable passes their
// addresses).
char const DialogMovieLarge[] = "Ra2ts_l"; // 0x825CE0
char const DialogMovieSmall[] = "Ra2ts_s"; // 0x825CE8

} // namespace

// gamemd 0x52B9B0 UI::StartDialogMovie(HWND) (?)
void UI::StartDialogMovie(void * dialog)
{
	void * const control = Platform::Get_Dialog_Item(dialog, 0x71A); // 0x7E14A8
	if (control == nullptr) {
		return;
	}
	int const width = Drawing::RenderWidth;   // 0x8A00A4
	int const x = width > 800 ? (width - 800) / 2 : 0;
	int const height = Drawing::RenderHeight; // 0x8A00A8
	int const y = height > 600 ? (height - 600) / 2 : 0;
	Platform::Set_Window_Pos(control, nullptr, x, y, -1, -1, 0xD); // 0x7E13F0; SWP_NOSIZE | NOZORDER | NOREDRAW
	Platform::Send_Message(control, 0x4E3, 1, 0);                  // 0x7E14A4
	char const * const movie = Drawing::RenderWidth == 640 ? DialogMovieSmall : DialogMovieLarge; // read again
	Platform::Send_Message(control, 0x4E4, 0, reinterpret_cast<std::intptr_t>(movie));
}

// gamemd 0x60D380 UI::RunModalDialog(LPCTSTR, DLGPROC, bool) (?)
int UI::RunModalDialog(char const * name, Platform::DialogProc proc, bool startMovie)
{
	void * const dialog = BeginDialog(name, proc, 0); // 0x622650
	int answer = 0;
	if (dialog == nullptr) {
		return 0;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
	// FocusOnWindow (0x622800) in line.
	Platform::Show_Window(dialog, 1);        // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Foreground_Window(dialog); // 0x7E14D0
	if (!Fixes::Enabled || InputManagerClass::Instance != nullptr) { // 0x87F770 (see FIX UIFocusNoInputManager)
		InputManagerClass::Instance->DoSomething(); // 0x54F720
	}
	if (startMovie) {
		StartDialogMovie(dialog); // 0x52B9B0
	}
	while (answer == 0) {
		Message_Pump(); // 0x5D4D50
		SessionClass const & session = SessionClass::Instance; // read again each round
		if (session.GameMode == 0 || session.GameMode == 5 || session.InLobby // 0xA8B238, 0xA8D60E
			|| session.Suspended != 0) { // 0xA8DAB4
			Game::CallBack(); // 0x48D080
		} else if (!Game::IsInMainLoop() && Game::MainLoop()) { // 0x55CBF0, 0x55D360
			break;
		}
	}
	EndDialog(dialog); // 0x622720
	return answer;
}

// gamemd 0x623170 UI::MoveDialog(HWND, int, int) (?)
void UI::MoveDialog(void * window, int x, int y)
{
	Point2D corner{0, 0};                                         // [esp+0x18]
	Point2D farCorner{Drawing::RenderWidth, Drawing::RenderHeight}; // [esp+0x20]; 0x8A00A4, 0x8A00A8
	Platform::Client_To_Screen(Game::hWnd, &corner);    // 0x7E14B8; 0xB73550
	Platform::Client_To_Screen(Game::hWnd, &farCorner); // not used after
	LTRBStruct rect; // [esp+0x08]
	if constexpr (Fixes::Enabled) {
		// FIX MoveDialogRectUnset: the executable reads the rectangle
		// whether GetWindowRect filled it or not; this starts it empty.
		rect = LTRBStruct{};
	}
	Platform::Get_Window_Rect(window, &rect); // 0x7E13BC
	int const width = rect.Right - rect.Left;
	int const height = rect.Bottom - rect.Top;
	if (x == -1) {
		x = rect.Left - corner.X;
	}
	if (y == -1) {
		y = rect.Top - corner.Y;
	}
	Platform::Move_Window(window, x, y, width, height, 0); // 0x7E1398
}

