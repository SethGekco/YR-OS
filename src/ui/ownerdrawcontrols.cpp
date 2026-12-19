// The owner-drawn dialogs' set-up (wave 19a, foundation): the window
// procedure dictionaries, the controls made owner-drawn, scaled and given
// their art, and the pieces StandardWndProc calls.
#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/pcx.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstring>

// gamemd 0x600660 OwnerDraw::HashWindow(HWND const &) (?)
unsigned OwnerDraw::HashWindow(void * const & window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window));
}

// The start-up constructors: 128 buckets and HashWindow each; their
// atexit destructors are the Dictionary destructor inline.
// gamemd 0x6006B0 OwnerDraw::DialogProcs initializer (?)
// gamemd 0x600750 OwnerDraw::DialogProcs exit routine (?)
OwnerDraw::WindowProcDict OwnerDraw::DialogProcs(0x80, &OwnerDraw::HashWindow);
// gamemd 0x600880 OwnerDraw::SubclassProcs initializer (?)
// gamemd 0x600920 OwnerDraw::SubclassProcs exit routine (?)
OwnerDraw::WindowProcDict OwnerDraw::SubclassProcs(0x80, &OwnerDraw::HashWindow);

// The window procedure dictionaries' out-of-line members.
// gamemd 0x624930 Dictionary<HWND, WNDPROC>::FindValue(HWND const &, WNDPROC * *) (?)
template bool Dictionary<void *, std::uintptr_t>::FindValue(void * const &, std::uintptr_t **);
// gamemd 0x624BE0 Dictionary<HWND, WNDPROC>::Expand() (?)
template void Dictionary<void *, std::uintptr_t>::Expand();
// gamemd 0x6249A0 Dictionary<HWND, WNDPROC>::Remove(HWND const &, WNDPROC *) (?)
template bool Dictionary<void *, std::uintptr_t>::Remove(void * const &, std::uintptr_t *);
// gamemd 0x624C80 Dictionary<HWND, WNDPROC>::KeyHash(HWND const &) const
template unsigned Dictionary<void *, std::uintptr_t>::KeyHash(void * const &) const;
// gamemd 0x625780 Dictionary<HWND, WNDPROC>::Shrink() (?)
void OwnerDraw::Shrink_Window_Procs(WindowProcDict & table)
{
	if (static_cast<unsigned>(table.MinTableSize) < table.TableSize && !table.KeepSize) { // jbe; cmp byte 1
		table.Shrink();
	}
}

int OwnerDraw::ExtraClassesRegistered = 0; // 0xAC48CC

unsigned OwnerDraw::DisabledTextColor = 0;       // 0xAC1CB4
unsigned OwnerDraw::DisabledBorderColor = 0;     // 0xAC1CA8
int OwnerDraw::ControlInsetPx = 0;               // 0xAC1DF0
int OwnerDraw::ScrollButtonBevelAlpha = 0;       // 0xAC1890
unsigned OwnerDraw::AltComboTextColor = 0;       // 0xAC1CB0
unsigned OwnerDraw::ImeCompositionTextColor = 0; // 0xAC4618
unsigned OwnerDraw::CaretColor = 0;              // 0xAC184C
unsigned OwnerDraw::UnusedMidGrayColor = 0;      // 0xAC4628
unsigned OwnerDraw::ListSelectionFillColor = 0;  // 0xAC4604
unsigned OwnerDraw::AltSelectionFillColor = 0;   // 0xAC4880
unsigned OwnerDraw::AltBorderColor = 0;          // 0xAC1DD8
unsigned OwnerDraw::AltDisabledTextColor = 0;    // 0xAC1AF8
unsigned OwnerDraw::AltDisabledBorderColor = 0;  // 0xAC4620
int OwnerDraw::DisabledOverlayAlpha = 0;         // 0xAC4898
unsigned OwnerDraw::SelectedTabTextColor = 0;    // 0xAC4608
unsigned OwnerDraw::UnusedDarkAccentColor = 0;   // 0xAC1B90

int Unsorted::PCXInitialized = 0; // 0xAC48D4

OwnerDraw::RecordList::RecordList()
{
	Count = 0;
	Capacity = 0;
	Items = nullptr;
}

OwnerDraw::RecordList::~RecordList()
{
	// The exit routine (0x775D90, marked on Instance below): the count
	// cleared, the block freed (the pointer kept).
	Count = 0;
	::operator delete(Items); // 0x7C8B3D
}

// gamemd 0x775D70 OwnerDraw::RecordList::Instance initializer (?)
// gamemd 0x775D90 OwnerDraw::RecordList::Instance exit routine (?)
OwnerDraw::RecordList OwnerDraw::RecordList::Instance;

int OwnerDraw::ScaleBaseWidth = 0;      // 0xB72F54
int OwnerDraw::ScaleBaseHeight = 0;     // 0xB72F58
int OwnerDraw::ScaleTargetWidth = 300;  // 0x849DE0  (data)
int OwnerDraw::ScaleTargetHeight = 163; // 0x849DE4  (data)

SHPStruct * OwnerDraw::FSBackgroundShape = nullptr;      // 0xB0FA6C
ConvertClass * OwnerDraw::FSBackgroundConvert = nullptr; // 0xB0FCC4
SHPStruct * OwnerDraw::MPScreenShape = nullptr;          // 0xB0FB1C
ConvertClass * OwnerDraw::MPScreenConvert = nullptr;     // 0xB0FBB4
SHPStruct * OwnerDraw::ScreenBackgroundShape = nullptr;  // 0xB0FB34

namespace {

// The element of `window`, made first when it is not in Dialogs: the
// executable builds a default element (0x623340, inline in some callers),
// inserts a copy (Insert, inline in some), looks the window up again
// (inline, some through KeyHash 0x625070) and destroys the default one
// (0x6233A0, inline in some).
OwnerDrawDialogElement * ElementOf(void * window)
{
	OwnerDrawDialogElement * element = OwnerDraw::Dialogs.Find(window);
	if (element == nullptr) {
		OwnerDrawDialogElement const blank;
		OwnerDraw::Dialogs.Insert(window, blank);
		element = OwnerDraw::Dialogs.Find(window);
	}
	return element;
}

// `window`'s entry in `procs` set to `procedure` unless it has one (the
// lookup and the insertion inline in the executable, the lookup without
// the Count test: the same answer over a built table).
void NoteProcedure(OwnerDraw::WindowProcDict & procs, void * window, std::uintptr_t procedure)
{
	if (procs.Find(window) == nullptr) {
		procs.Insert(window, procedure); // the node operator new (0xC), Expand 0x624BE0
	}
}

} // namespace

// gamemd 0x603F00 OwnerDraw::GetTooltipText(HWND, HWND, int) (?)
WideWstring OwnerDraw::GetTooltipText(void * dialog, void * control, int value)
{
	TooltipTextRequest request; // the text 0x7B66C0
	request.Control = control;
	request.Value = value;
	Platform::Send_Message(dialog, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)); // 0x7E14A4
	WideWstring text(request.Text); // 0x7B6720; the request's text freed (0x7B6760)
	return text;
}

// gamemd 0x603FC0 OwnerDraw::GetTooltipTextAt(HWND, HWND, unsigned, int) (?)
WideWstring OwnerDraw::GetTooltipTextAt(void * dialog, void * control, unsigned low, int high)
{
	// Send4E8 (0x603E10) inline: high above low, each cut to a word.
	unsigned const word = (static_cast<unsigned>(high) & 0xFFFF) << 16 | (low & 0xFFFF);
	int const value = static_cast<int>(Platform::Send_Message(control, 0x4E8, 0,
		static_cast<std::intptr_t>(static_cast<int>(word)))); // 0x7E14A4
	// GetTooltipText (0x603F00) inline.
	TooltipTextRequest request; // the text 0x7B66C0
	request.Control = control;
	request.Value = value;
	Platform::Send_Message(dialog, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request)); // 0x7E14A4
	WideWstring const copy(request.Text); // 0x7B6720, in the slot of `high`; the request's text freed (0x7B6760)
	return WideWstring(copy); // 0x7B6720; the copy freed (0x7B6760)
}

// gamemd 0x60D450 UI::RegisterComboDropAndNewEditClasses()
void UI::RegisterComboDropAndNewEditClasses()
{
	if (OwnerDraw::ExtraClassesRegistered == 1) {
		return;
	}
	OwnerDraw::ExtraClassesRegistered = 1;
	Platform::WindowClass drop; // rep stosd 10 words
	drop.Instance = Game::hInstance; // 0xB732F0
	drop.Style = 3;                  // CS_VREDRAW | CS_HREDRAW
	drop.Procedure = OwnerDraw::ComboDropWindowHandler;
	drop.MenuName = "ComboDropWin";  // 0x8357A0, also the class name
	drop.ClassName = "ComboDropWin";
	Platform::Register_Class(&drop); // 0x7E14D8
	Platform::WindowClass edit;
	edit.Style = 0x83;               // CS_VREDRAW | CS_HREDRAW | CS_DBLCLKS
	edit.Procedure = OwnerDraw::NewEditDefaultHandler;
	edit.Instance = Game::hInstance;
	edit.ClassName = "NewEdit";      // 0x833720
	Platform::Register_Class(&edit);
}

// gamemd 0x60D520 OwnerDraw::NewEditDefaultHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::NewEditDefaultHandlerProc(void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return Platform_DefWindowProc(window, message, static_cast<unsigned long>(wParam),
		static_cast<long>(lParam)); // DefWindowProcA 0x7E1394
}

// gamemd 0x6213A0 OwnerDraw::DrawItem(DRAWITEMSTRUCT*)
void OwnerDraw::DrawItem(DrawItemStruct const * drawItem)
{
	if (DSurface::Primary == nullptr || DSurface::Alternate == nullptr) { // 0x887308, 0x887310
		return;
	}
	void * const control = drawItem->HwndItem; // +0x14
	// The rectangles and the border's size are worked out and not used.
	LTRBStruct display{};
	UI::GetDisplayRect(control, &display); // 0x775690
	LTRBStruct client{};
	Platform::Get_Client_Rect(control, &client); // 0x7E14C4
	auto const style = static_cast<unsigned>(Platform::Get_Window_Long(control, -16)); // 0x7E1474; GWL_STYLE
	if ((style & 0x800000) != 0) {      // WS_BORDER
		Platform::Get_System_Metrics(5); // 0x7E13EC; SM_CXBORDER
		Platform::Get_System_Metrics(6); // SM_CYBORDER
	}
	if (drawItem->CtlType != 4) { // ODT_BUTTON
		return;
	}
	// The lookup of 0xAC1B00 inline.
	OwnerDrawDialogElement * const element = Dialogs.Find(control);
	if (element == nullptr) {
		return;
	}
	element->SetDrawItemState(static_cast<int>(drawItem->ItemState)); // +0xE8 from +0x10
	Platform::Invalidate_Rect(control, &drawItem->RcItem, 0); // 0x7E149C; +0x1C
	Platform::Update_Window(control);                          // 0x7E146C
}

// gamemd 0x60F320 OwnerDraw::ReplaceEditWithListboxProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::ReplaceEditWithListboxProc(void * control, std::intptr_t)
{
	auto const style = static_cast<unsigned>(Platform::Get_Window_Long(control, -16)); // 0x7E1474; GWL_STYLE
	Platform::Set_Window_Long(control, -21, 0); // 0x7E1470; GWL_USERDATA
	if ((style & 0x10000000) == 0 || (style & 0x08000000) != 0) { // WS_VISIBLE, WS_DISABLED
		return 1;
	}
	char className[0x80];
	Platform::Get_Class_Name(control, className, 0x80); // 0x7E14DC
	if (std::strcmp(className, "Edit") != 0) {           // 0x833728
		return 1;
	}
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	LTRBStruct rect{};
	LTRBStruct parentRect{};
	UI::GetDisplayRect(control, &rect);      // 0x775690
	UI::GetDisplayRect(parent, &parentRect);
	// WS_CHILD | LBS_OWNERDRAWFIXED | LBS_NOTIFY, with WS_TABSTOP as the edit
	// has it.
	unsigned const listStyle = (style & 0x10000) != 0 ? 0x40010110u : 0x40000110u;
	void * const list = Platform::Create_Window_Ex(0, "ListBox", nullptr, listStyle, rect.Left - parentRect.Left,
		rect.Top - parentRect.Top, rect.Right - rect.Left, rect.Bottom - rect.Top, parent, nullptr, Game::hInstance,
		nullptr); // 0x7E14D4; 0x833718, 0xB732F0
	auto * const standIn = new EditStandIn; // 0x7C8E17; never freed
	standIn->ClassName = "NewEdit";          // 0x833720
	standIn->Style = static_cast<int>(Platform::Get_Window_Long(control, -16));
	Platform::Set_Window_Long(list, -21, reinterpret_cast<std::intptr_t>(standIn));
	Platform::Enable_Window(control, 0); // 0x7E14A0
	Platform::Show_Window(control, 0);   // 0x7E1498; SW_HIDE
	Platform::Enable_Window(list, 1);
	Platform::Show_Window(list, 1);      // SW_SHOWNORMAL
	std::intptr_t const editId = Platform::Get_Window_Long(control, -12); // GWL_ID
	std::intptr_t const listId = Platform::Get_Window_Long(list, -12);
	Platform::Set_Window_Long(control, -12, listId);
	Platform::Set_Window_Long(list, -12, editId);
	return 1;
}

// gamemd 0x60F760 OwnerDraw::SetNeedsControlImage(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::SetNeedsControlImage(void * window, std::intptr_t value)
{
	// The lookup, the default element, Insert and the destructor inline.
	ElementOf(window)->NeedsControlImage = static_cast<int>(value); // +0x20
	return 1;
}

// gamemd 0x60F4B0 OwnerDraw::PrepareDialogChildControls(HWND, int)
int OwnerDraw::PrepareDialogChildControls(void * dialog, std::intptr_t param)
{
	UI::RegisterComboDropAndNewEditClasses(); // 0x60D450
	PositionedDialog = dialog;                // 0xAC48A8
	Platform::Enum_Child_Windows(dialog, &SetNeedsControlImage, 1); // 0x7E14E4
	// SetNeedsControlImage(dialog, 1) inline (Insert 0x624530 and KeyHash
	// 0x625070 called, the default element's destructor 0x6233A0).
	SetNeedsControlImage(dialog, 1);
	Platform::Enum_Child_Windows(dialog, &ReplaceEditWithListboxProc, 1);
	Platform::Enum_Child_Windows(dialog, &RegisterChildControlProc, param);
	RegisterChildControlProc(dialog, param);
	Platform::Enum_Child_Windows(dialog, &SetNeedsControlImage, 0);
	// SetNeedsControlImage(dialog, 0) inline (Insert 0x624530, FindValue
	// 0x624760, the default element's text, list and edit text freed).
	SetNeedsControlImage(dialog, 0);
	return 1;
}

// gamemd 0x60F9A0 OwnerDraw::RegisterChildControlProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::RegisterChildControlProc(void * window, std::intptr_t param)
{
	char className[0x80];
	Platform::Get_Class_Name(window, className, 0x80); // 0x7E14DC
	auto const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // 0x7E1474; GWL_STYLE
	// The rectangles are asked and not used.
	LTRBStruct display{};
	UI::GetDisplayRect(window, &display); // 0x775690
	LTRBStruct client{};
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	SessionIpb::RegisterHwnd(window);           // 0x53E3C0

	DisabledTextColor = 0x9F;
	DisabledBorderColor = 0x9F;
	ControlInsetPx = 1;
	ScrollButtonBevelAlpha = 0x7F;
	PrimaryTextColor = 0xFFFF;
	AltComboTextColor = 0xEEEEEE;
	ImeCompositionTextColor = 0x9F9F;
	CaretColor = 0xFFFFFF;
	UnusedMidGrayColor = 0x808080;
	ListSelectionFillColor = 0xFF;
	AltSelectionFillColor = 0x626262;
	DefaultBorderColor = 0xFF;
	AltBorderColor = 0x929292;
	BevelLightColor = 0xC5BEA7;
	BevelShadowColor = 0x807A68;
	AltDisabledTextColor = 0x8F8F8F;
	AltDisabledBorderColor = 0x646464;
	DisabledOverlayAlpha = 0x60;
	SelectedTabTextColor = 0xAAAA;
	TooltipBackgroundColor = 0x221B0B;
	UnusedDarkAccentColor = 0x443716;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] Color.Border1=, Color.Border2=,
		// Color.Text=, Color.Selection=, Color.Disabled=, Color.Observer.*
		// (Ares 0.2).
		Library::Gamma2::Ui_Global_Colors();
	}
	if (Unsorted::PCXInitialized == 0) {
		InitUIColorShifts(); // 0x61F190 inline
		LoadPCXFiles();      // 0x61F210
		Unsorted::PCXInitialized = 1;
	}

	int type = 0xB;
	std::uintptr_t procedure = 0;
	auto const * const standIn = reinterpret_cast<EditStandIn const *>(Platform::Get_Window_Long(window, -21)); // GWL_USERDATA
	if (standIn != nullptr) {
		// strcpy inline (the only stand-in names "NewEdit").
		if constexpr (Fixes::Enabled) {
			// FIX OwnerDrawStandInClassBound: the executable copies the
			// stand-in's whole name into its 128 bytes (strcpy), past them
			// for a longer name; this stops at the buffer's end.
			std::strncpy(className, standIn->ClassName, sizeof(className) - 1);
			className[sizeof(className) - 1] = '\0';
		} else {
			std::strcpy(className, standIn->ClassName);
		}
	}
	if (std::strcmp(className, "ScrollBar") == 0) { // 0x83585C
		procedure = ScrollBarHandler;
		type = 8;
	} else if (std::strcmp(className, "ListBox") == 0) { // 0x833718
		procedure = ListBoxHandler;
		type = 4;
	} else if (std::strcmp(className, "ComboBox") == 0) { // 0x83370C
		procedure = ComboBoxHandler;
		type = 3;
	} else if (std::strcmp(className, "msctls_trackbar32") == 0) { // 0x835848
		procedure = TrackBarHandler;
		type = 7;
	} else if (std::strcmp(className, "msctls_progress32") == 0) { // 0x835834
		procedure = ProgressHandler;
		type = 6;
	} else if (std::strcmp(className, "NewEdit") == 0) { // 0x833720
		procedure = NewEditHandler;
		type = 1;
	} else if (std::strcmp(className, "Edit") == 0) { // 0x833728
		procedure = EditHandler;
		type = 1;
	} else if (std::strcmp(className, "Static") == 0) { // 0x83582C
		procedure = StaticHandler;
		type = 2;
	} else if (std::strcmp(className, "SysTabControl32") == 0) { // 0x83581C
		procedure = SysTabHandler;
		type = 0xA;
	} else if (std::strcmp(className, "Button") == 0) { // 0x835814
		// By the style's low bits (each test on the low byte): a group box
		// (7), an owner-drawn button (0xB), a check box (3), an automatic
		// radio button (9); none for any other (a push button).
		type = 0;
		if ((style & 7) == 7) {
			procedure = GroupBoxButtonHandler;
		} else if ((style & 0xB) == 0xB) {
			procedure = OwnerDrawButtonHandler;
		} else if ((style & 3) == 3) {
			procedure = CheckBoxButtonHandler;
		} else if ((style & 9) == 9) {
			procedure = AutoRadioButtonHandler;
		}
	} else if (std::strcmp(className, "msctls_hotkey32") == 0) { // 0x835804
		procedure = HotkeyHandler;
		type = 9;
	} else {
		procedure = SysListViewHandler;
	}

	auto const old = static_cast<std::uintptr_t>(
		Platform::Set_Window_Long(window, -4, static_cast<std::intptr_t>(DefaultHandler))); // 0x7E1470; GWLP_WNDPROC
	NoteProcedure(SubclassProcs, window, procedure); // 0xAC18C0
	NoteProcedure(DialogProcs, window, old);         // 0xAC1B48

	OwnerDrawDialogElement * const element = ElementOf(window);
	element->ControlType = type;                  // +0x68
	element->EnumParam = static_cast<int>(param); // +0x00
	if (standIn != nullptr) {
		element->NewEditStyleFlags = standIn->Style; // +0x54
	}

	std::uintptr_t previous = 0;
	std::uintptr_t * found = nullptr;
	if (DialogProcs.FindValue(window, &found) && found != nullptr) { // 0x624930
		previous = *found;
	}
	char text[0x800];
	text[0] = '\0';
	Platform::Call_Window_Proc(previous, window, 0xD, sizeof(text), reinterpret_cast<std::intptr_t>(text)); // 0x7E1488; WM_GETTEXT
	WideChar const * label = nullptr;
	if (text[0] != '\0') {
		label = StringTable::LoadString(text, nullptr, "D:\\ra2mdpost\\ownrdraw.cpp", 0x1CE0); // 0x734E60; 0x833730
	}
	element->SetTextBuffer(label); // 0x623560
	element->HasText = 0;          // +0x2C
	Platform::Send_Message(window, 0x497, 0, 0); // 0x7E14A4
	return 1;
}

// gamemd 0x775BA0 OwnerDraw::ScaleControls(HWND)
void OwnerDraw::ScaleControls(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &ScaleControl, 1); // 0x7E14E4
	ScaleControl(dialog, 0);
}

// gamemd 0x775B40 OwnerDraw::NullDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK OwnerDraw::NullDialogProc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

// gamemd 0x775B50 OwnerDraw::MeasureDialog(int, DLGPROC, int, OwnerDrawLayoutSize *) (?)
int OwnerDraw::MeasureDialog(int id, std::intptr_t (*proc)(void *, unsigned, std::uintptr_t, std::intptr_t), int unused,
	OwnerDrawLayoutSize * size)
{
	(void)unused; // `ret 8`
	void * const dialog = Platform::Create_Dialog_Param(Game::hInstance,
		reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id & 0xFFFF)), nullptr, proc, 0); // 0xB732F0; 0x7E1508
	// Modelling: the executable's rectangle is uninitialized stack when
	// GetClientRect fails; here zeros.
	LTRBStruct client{};
	Platform::Get_Client_Rect(dialog, &client); // 0x7E14C4
	Platform::Destroy_Window(dialog);           // 0x7E13F4
	size->Width = client.Right;
	size->Height = client.Bottom;
	return 1;
}

// gamemd 0x775BC0 OwnerDraw::ScaleControl(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::ScaleControl(void * window, std::intptr_t child)
{
	LTRBStruct rect{};
	Platform::Get_Window_Rect(window, &rect); // 0x7E13BC
	char className[0x80];
	Platform::Get_Class_Name(window, className, 0x80); // 0x7E14DC
	if (std::strcmp(className, "ComboBox") == 0) {      // 0x83370C
		Platform::Send_Message(window, 0x152, 0, reinterpret_cast<std::intptr_t>(&rect)); // CB_GETDROPPEDCONTROLRECT
	}
	if (child != 0) {
		auto * const owner = reinterpret_cast<void *>(Platform::Get_Window_Long(window, -8)); // GWL_HWNDPARENT
		LTRBStruct ownerRect{};
		Platform::Get_Window_Rect(owner, &ownerRect);
		rect.Left -= ownerRect.Left;
		rect.Right -= ownerRect.Left;
		rect.Top -= ownerRect.Top;
		rect.Bottom -= ownerRect.Top;
	}
	if (ScaleBaseWidth == 0) {
		void * const measure = Platform::Create_Dialog_Param(Game::hInstance,
			reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC6)), nullptr, &NullDialogProc, 0); // 0x7E1508
		LTRBStruct base{};
		Platform::Get_Client_Rect(measure, &base); // 0x7E14C4
		Platform::Destroy_Window(measure);         // 0x7E13F4
		ScaleBaseWidth = base.Right;
		ScaleBaseHeight = base.Bottom;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ScaleControlZeroBase: the executable divides by the base size
		// (idiv) and faults when the measure gave 0; this moves nothing
		// then.
		if (ScaleBaseWidth == 0 || ScaleBaseHeight == 0) {
			return 1;
		}
	}
	// Each product divided toward zero (idiv); the new right and bottom
	// edges are worked out and not used.
	int const width = (rect.Right - rect.Left + 1) * ScaleTargetWidth / ScaleBaseWidth;
	int const height = (rect.Bottom - rect.Top + 1) * ScaleTargetHeight / ScaleBaseHeight;
	int const left = ScaleTargetWidth * rect.Left / ScaleBaseWidth;
	int const top = ScaleTargetHeight * rect.Top / ScaleBaseHeight;
	Platform::Move_Window(window, left, top, width, height, 1); // 0x7E1398
	return 1;
}

// gamemd 0x72D820 OwnerDraw::GetMPScreenConvert() (?)
ConvertClass * OwnerDraw::GetMPScreenConvert()
{
	return MPScreenConvert;
}

// gamemd 0x72DAE0 OwnerDraw::GetFSBackgroundConvert() (?)
ConvertClass * OwnerDraw::GetFSBackgroundConvert()
{
	return FSBackgroundConvert;
}

// gamemd 0x72AFF0 OwnerDraw::GetDialogConvert() (?)
ConvertClass * OwnerDraw::GetDialogConvert()
{
	return DialogConvert;
}

// gamemd 0x60CF00 OwnerDraw::LoadNotInGameResources(HWND)
void OwnerDraw::LoadNotInGameResources(void * dialog)
{
	// The lookup of 0xAC1B00 inline.
	OwnerDrawDialogElement * const element = Dialogs.Find(dialog);
	if (element == nullptr) {
		return;
	}
	ConvertClass * drawer = nullptr;
	SHPStruct * background = MainScreenSmallShape; // 0xB0FB50
	SHPStruct * backgroundEx = nullptr;
	switch (element->DialogID) { // +0x6C
	case 0x94:
		drawer = GetFSBackgroundConvert(); // 0x72DAE0
		background = backgroundEx = FSBackgroundShape;
		break;
	case 0x108:
		drawer = GetMPScreenConvert(); // 0x72D820
		background = backgroundEx = MPScreenShape;
		break;
	case 0x103:
	case 0xBC6:
	case 0xBC7:
		drawer = GetScreenAnimConvert(); // 0x72D450
		background = backgroundEx = ScreenBackgroundShape;
		break;
	case 0x6B:
		drawer = GetCustomizeBattleConvert(); // 0x72D210
		backgroundEx = CustomizeBattleArt.Shape;
		break;
	case 0x102:
	case 0xBC:
	case 0xBD:
	case 0xC2:
	case 0xC9:
		drawer = GetCoopGameSetupConvert(); // 0x72D030
		backgroundEx = CoopGameSetupArt.Shape;
		break;
	case 0x113:
		drawer = GetCustomMatchLobbyConvert(); // 0x72CE50
		backgroundEx = CustomMatchLobbyArt.Shape;
		break;
	case 0x114:
		drawer = GetMyInformationConvert(); // 0x72CAB0
		backgroundEx = MyInformationArt.Shape;
		break;
	case 0x10E:
	case 0x11C:
		drawer = GetMultiplaySelectionConvert(); // 0x72C8D0
		backgroundEx = MultiplaySelectionArt.Shape;
		break;
	case 0x10F:
	case 0x11D:
		drawer = GetLoginConvert(); // 0x72C6F0
		backgroundEx = LoginArt.Shape;
		break;
	case 0xE6:
	case 0xF3:
	case 0xF4:
		drawer = GetRegistrationConvert(); // 0x72C510
		backgroundEx = RegistrationArt.Shape;
		break;
	case 0xE7:
		drawer = GetNewNickConvert(); // 0x72C330
		backgroundEx = NewNickArt.Shape;
		break;
	case 0x116:
		drawer = GetBuddyListConvert(); // 0x72C150
		backgroundEx = BuddyListArt.Shape;
		break;
	case 0x117:
		drawer = GetQuickMatchConvert(); // 0x72BF70
		backgroundEx = QuickMatchArt.Shape;
		break;
	case 0x112:
		drawer = GetAutoLoginQueryConvert(); // 0x72BD90
		backgroundEx = AutoLoginQueryArt.Shape;
		break;
	case 0x2BC:
		drawer = GetWOLOptionsConvert(); // 0x72BBB0
		backgroundEx = WOLOptionsArt.Shape;
		break;
	case 0xD6:
		drawer = GetWOLSoundOptionsConvert(); // 0x72B9D0
		backgroundEx = WOLSoundOptionsArt.Shape;
		break;
	default:
		drawer = GetShellConvert(); // 0x72E280
		backgroundEx = MainScreenLargeShape; // 0xB0FA04
		break;
	}
	element->StaticShapeDrawer = drawer;         // +0x74
	element->DialogBackground = background;      // +0xE0
	element->DialogBackgroundEx = backgroundEx;  // +0xE4
}

// gamemd 0x600560 InitCommonDialogStuff()
void InitCommonDialogStuff()
{
	using namespace OwnerDraw;
	ControlInsetPx = 1;                // 0xAC1DF0
	ListSelectionFillColor = 0xFF;     // 0xAC4604
	DefaultBorderColor = 0xFF;         // 0xAC4624
	ScrollButtonBevelAlpha = 0x7F;     // 0xAC1890
	PrimaryTextColor = 0xFFFF;         // 0xAC18A4
	AltComboTextColor = 0xEEEEEE;      // 0xAC1CB0
	ImeCompositionTextColor = 0x9F9F;  // 0xAC4618
	CaretColor = 0xFFFFFF;             // 0xAC184C
	UnusedMidGrayColor = 0x808080;     // 0xAC4628
	AltSelectionFillColor = 0x626262;  // 0xAC4880
	AltBorderColor = 0x929292;         // 0xAC1DD8
	BevelLightColor = 0xC5BEA7;        // 0xAC1B98
	BevelShadowColor = 0x807A68;       // 0xAC1B94
	DisabledTextColor = 0x9F;          // 0xAC1CB4
	AltDisabledTextColor = 0x8F8F8F;   // 0xAC1AF8
	DisabledBorderColor = 0x9F;        // 0xAC1CA8
	AltDisabledBorderColor = 0x646464; // 0xAC4620
	DisabledOverlayAlpha = 0x60;       // 0xAC4898
	SelectedTabTextColor = 0xAAAA;     // 0xAC4608
	TooltipBackgroundColor = 0x221B0B; // 0xAC48B0
	UnusedDarkAccentColor = 0x443716;  // 0xAC1B90
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [UISettings] Color.Border1=, Color.Border2=,
		// Color.Text=, Color.Selection=, Color.Disabled=, Color.Observer.*
		// (Ares 0.2).
		Library::Gamma2::Ui_Global_Colors();
	}
}

// gamemd 0x610570 OwnerDraw::ReleaseChildWindowProc(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::ReleaseChildWindowProc(void * window, std::intptr_t)
{
	std::uintptr_t removedProcedure = 0; // [esp+0x08]
	DialogProcs.Remove(window, &removedProcedure); // 0x6249A0 (0xAC1B48)
	{
		// The element's constructor and destructor inline (the edit
		// text's through 0x624480 with 1).
		OwnerDrawDialogElement removed;
		Dialogs.Remove(window, &removed); // 0x624CA0
	}
	// Inline: the load test, the walk and Shrink_Window_Procs (0x625780).
	SubclassProcs.Remove(window, &removedProcedure); // (0xAC18C0)
	std::intptr_t const info = Platform::Get_Window_Long(window, -21); // 0x7E1474; GWL_USERDATA
	if (info != 0) {
		::operator delete(reinterpret_cast<void *>(info)); // 0x7C8B3D
	}
	Platform::Set_Window_Long(window, -21, 0); // 0x7E1470
	SessionIpb::UnregisterHwnd(window); // 0x53E420
	return 1;
}

// gamemd 0x610360 OwnerDraw::ReleaseWindow(HWND) (?)
int OwnerDraw::ReleaseWindow(void * dialog)
{
	Platform::Enum_Child_Windows(dialog, &ReleaseChildWindowProc, 0); // 0x7E14E4; 0x610570
	std::uintptr_t removedProcedure = 0; // [esp+0x10]
	DialogProcs.Remove(dialog, &removedProcedure); // 0x6249A0 (0xAC1B48)
	{
		OwnerDrawDialogElement removed; // the constructor and destructor inline (0x623460, 0x7B6760)
		Dialogs.Remove(dialog, &removed); // 0x624CA0
	}
	SubclassProcs.Remove(dialog, &removedProcedure); // inline (0xAC18C0; Shrink_Window_Procs 0x625780)
	std::intptr_t const info = Platform::Get_Window_Long(dialog, -21); // GWL_USERDATA
	if (info != 0) {
		::operator delete(reinterpret_cast<void *>(info));
	}
	Platform::Set_Window_Long(dialog, -21, 0);
	SessionIpb::UnregisterHwnd(dialog); // 0x53E420
	return 1;
}

