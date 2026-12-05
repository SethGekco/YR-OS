#include "shell/mainwindow.h"

#include "audio/audiocontroller.h"
#include "command/commandclass.h"
#include "core/basicstructures.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/registry.h"
#include "platform/serverregistration.h"
#include "platform/storage.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "shell/gamewindow.h"
#include "shell/msengine.h"
#include "sidebar/sidebarclass.h"
#include "ui/cctooltip.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

char const MainWindow::ClassName[] = "Yuri's Revenge";
void * MainWindow::Icon = nullptr;
void * MainWindow::Cursor = nullptr;
int MainWindow::ShowCommand = 0;
bool MainWindow::MouseCaptured = false;
bool MainWindow::WheelBusy = false;
bool MainWindow::Minimized = false;

namespace {

// The application class, {B45A4A81-86DA-11D1-B706-00A024DDAFD1} (0x7E9520),
// and the type library, {B45A4A80-86DA-11D1-B706-00A024DDAFD1} (0x7E9510).
ClassID const ApplicationId{0xB45A4A81u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const TypeLibraryId{0xB45A4A80u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

char const ProductName[] = "Tiberian Sun";            // 0x840B4C
char const VersionedProgId[] = "WW.TiberianSun.1";    // 0x840B5C
char const ProgId[] = "WW.TiberianSun";               // 0x840B34

// `id`'s text narrowed into `out` (0x27 bytes): StringFromGUID2 (0x7E15E0)
// into a buffer of 0x27 units, then WideCharToMultiByte (0x7E124C, CP_ACP,
// the whole text with its terminator).
void Class_Id_Text(ClassID const & id, char * out)
{
	WideChar wide[0x28] = {};
	Platform::String_From_GUID(id, wide, 0x27);
	Platform::Wide_To_Multi_Byte(wide, -1, out, 0x27);
}

// The window messages the procedure looks at.
unsigned const WM_CREATE = 0x1;
unsigned const WM_DESTROY = 0x2;
unsigned const WM_MOVE = 0x3;
unsigned const WM_PAINT = 0xF;
unsigned const WM_ERASEBKGND = 0x14;
unsigned const WM_SHOWWINDOW = 0x18;
unsigned const WM_ACTIVATEAPP = 0x1C;
unsigned const WM_SYSCOMMAND = 0x112;
unsigned const WM_RBUTTONUP = 0x205;
unsigned const WM_MOUSEWHEEL = 0x20A;
unsigned const WM_MOVING = 0x216;
unsigned const WM_IME_CHAR = 0x286;

// The units of OwnerDraw::IMEResultString (0xB730EC, 0x116 of them) and of
// OwnerDraw::IMECompositionString (0xB73318), which follows it directly in
// the executable's data.
std::size_t const ResultUnits = sizeof(OwnerDraw::IMEResultString) / sizeof(WideChar);
std::size_t const CompositionUnits = sizeof(OwnerDraw::IMECompositionString) / sizeof(WideChar);

// Unit `index` of the two strings as the executable lays them out, one
// after the other; null past both. Modelling: what lies beyond the
// composition string (0xB7351A on) is not modelled.
WideChar * Result_Unit(std::size_t index)
{
	if (index < ResultUnits) {
		return &OwnerDraw::IMEResultString[index];
	}
	if (index < ResultUnits + CompositionUnits) {
		return &OwnerDraw::IMECompositionString[index - ResultUnits];
	}
	return nullptr;
}

// WM_IME_CHAR: the character (a lead byte in its second byte when there is
// one) widened through the ANSI code page (OwnerDraw::ConvertIMECharToWide's
// steps, in line here; 0 when that does not give one unit) and appended to
// IMEResultString, terminated. Quirk kept: there is no bound; the string's
// end is found with wcslen (0x7CA405) and, as in the executable, a full
// string runs on into IMECompositionString.
void Append_IME_Char(std::uintptr_t wParam, std::intptr_t lParam)
{
	std::size_t length = 0;
	while (WideChar const * const unit = Result_Unit(length)) {
		if (*unit == 0) {
			break;
		}
		++length;
	}
	if constexpr (Fixes::Enabled) {
		// A character that would not fit with its terminator is dropped
		// (see FIX IMEResultBound in Main_Window_Procedure).
		if (length + 1 >= ResultUnits) {
			return;
		}
	}
	WideChar const character = OwnerDraw::ConvertIMECharToWide(static_cast<unsigned>(wParam), static_cast<long>(lParam)); // 0x7781B0
	if (WideChar * const unit = Result_Unit(length)) {
		*unit = character;
	}
	if (WideChar * const unit = Result_Unit(length + 1)) {
		*unit = 0;
	}
}

} // namespace

// gamemd 0x6BB2E0 MainWindow::Set_Key_Value(char const *, char const *, char const *) (?)
bool MainWindow::Set_Key_Value(char const * key, char const * subkey, char const * value)
{
	// lstrcpyA, then lstrcatA "\\" (0x815E74) and the subkey into 0x104
	// bytes, unbounded (quirk kept; every key the game passes is far
	// shorter).
	char path[0x104];
	if constexpr (Fixes::Enabled) {
		// FIX MainWindowKeyPathBound: the executable's lstrcpyA and lstrcatA
		// copy the key and subkey into its 0x104 stack bytes unbounded; this
		// cuts the path at the buffer's end.
		if (subkey != nullptr) {
			std::snprintf(path, sizeof(path), "%s\\%s", key, subkey);
		} else {
			std::snprintf(path, sizeof(path), "%s", key);
		}
	} else {
		std::strcpy(path, key);
		if (subkey != nullptr) {
			std::strcat(path, "\\");
			std::strcat(path, subkey);
		}
	}
	void * handle = nullptr;
	if (Platform::Registry_Create_Key(Platform::RegistryClassesRoot, path, Platform::RegistryAllAccess, &handle) != 0) { // 0x7E1018
		return false;
	}
	bool done = true;
	if (value != nullptr) {
		unsigned const size = static_cast<unsigned>(std::strlen(value)) + 1; // lstrlenA + 1
		done = Platform::Registry_Write_Value(handle, nullptr, Platform::RegistryString, value, size) == 0; // 0x7E1014
	}
	Platform::Registry_Close_Key(handle); // 0x7E1004
	return done;
}

// gamemd 0x6BB390 MainWindow::Register_Server() (?)
int MainWindow::Register_Server()
{
	char module[0x104] = {};
	Platform::Module_File_Name(module, 0x104); // GetModuleFileNameA 0x7E11A8 of Game::hInstance (0xB732F0)
	char application[0x28] = {}; // esp+0x18
	char library[0x28] = {};     // esp+0x174
	Class_Id_Text(ApplicationId, application);
	Class_Id_Text(TypeLibraryId, library);
	char classKey[0x30]; // esp+0x40: "CLSID\" (0x840B70) and the class id
	std::snprintf(classKey, sizeof(classKey), "CLSID\\%s", application);

	// The program ids' keys: Set_Key_Value's body in line five times
	// (0x6BB44F .. 0x6BB6AB; the executable's value tests are constants),
	// the answers not looked at.
	Set_Key_Value(VersionedProgId, nullptr, ProductName);
	Set_Key_Value(VersionedProgId, "CLSID", application);
	Set_Key_Value(ProgId, nullptr, ProductName);
	Set_Key_Value(ProgId, "CurVer", VersionedProgId);
	Set_Key_Value(ProgId, "CLSID", application);
	// The class id's keys, by call; the answers not looked at.
	Set_Key_Value(classKey, nullptr, ProductName);
	Set_Key_Value(classKey, "ProgID", VersionedProgId);
	Set_Key_Value(classKey, "VersionIndependentProgID", ProgId);
	Set_Key_Value(classKey, "NotInsertable", nullptr);
	Set_Key_Value(classKey, "InprocServer32", module);
	Set_Key_Value(classKey, "Typelib", library);

	// LoadTypeLib (OLEAUT32 ordinal 161, 0x7E1360) of RA2.TLB (0x840AD0):
	// Windows registers a library loaded by a bare file name. The library
	// is released (slot 2) when one came back; the answer is not looked at.
	Platform::ITypeLib * typeLibrary = nullptr; // esp+0x14
	Platform::Load_Type_Lib(u"RA2.TLB", &typeLibrary);
	if (typeLibrary != nullptr) {
		typeLibrary->Release();
	}
	return 0;
}

// gamemd 0x6BB760 MainWindow::Unregister_Server() (?)
int MainWindow::Unregister_Server()
{
	// The class id's text: StringFromGUID2 into 0x27 units, then
	// WideCharToMultiByte with flags 0x20 (WC_SEPCHARS, which changes
	// nothing for the id's ASCII text).
	char application[0x28] = {}; // esp+0x48
	Class_Id_Text(ApplicationId, application);
	char classKey[0x48]; // esp+0x00: lstrcpyA "CLSID\\" (0x840B70), lstrcatA the id
	std::strcpy(classKey, "CLSID\\");
	std::strcat(classKey, application);
	unsigned const root = Platform::RegistryClassesRoot; // 0x80000000
	Platform::Registry_Delete_Key(root, "WW.TiberianSun\\CurVer");   // 0x840BB0
	Platform::Registry_Delete_Key(root, "WW.TiberianSun\\CLSID");    // 0x840B98
	Platform::Registry_Delete_Key(root, ProgId);                      // 0x840B34
	Platform::Registry_Delete_Key(root, "WW.TiberianSun.1\\CLSID");  // 0x840B80
	Platform::Registry_Delete_Key(root, VersionedProgId);             // 0x840B5C
	// wsprintfA "%s\\%s" (0x840B78) into 300 bytes for each subkey.
	char path[300];
	for (char const * subkey : {"ProgID", "VersionIndependentProgID", "NotInsertable", "InprocServer32", "Typelib"}) {
		std::snprintf(path, sizeof(path), "%s\\%s", classKey, subkey);
		Platform::Registry_Delete_Key(root, path);
	}
	Platform::Registry_Delete_Key(root, classKey);
	return 0;
}

// gamemd 0x777C30 MainWindow::Create(HINSTANCE, int, int, int) (?)
void MainWindow::Create(void * instance, int show, int width, int height)
{
	Platform::Init_Common_Controls(); // COMCTL32 ordinal 17
	Icon = Platform::Load_Icon(instance, 0x5D);
	// Quirk kept: the cursor comes from the game's module, the icon from
	// `instance` (the same module when WinMain calls).
	Cursor = Platform::Load_Cursor(Game::hInstance, 0x68); // 0xB732F0

	Platform::WindowClass windowClass; // esp+0x20
	windowClass.Style = 3;             // CS_VREDRAW | CS_HREDRAW
	windowClass.Procedure = reinterpret_cast<std::uintptr_t>(&Main_Window_Procedure); // 0x7775C0
	windowClass.Instance = instance;
	windowClass.Icon = Icon;
	windowClass.Cursor = Cursor;
	windowClass.ClassName = ClassName; // 0x849F48
	Platform::Register_Class(&windowClass);

	if (DSurface::WindowedMode) { // 0x89F978
		// Made at no size (WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX |
		// WS_CLIPCHILDREN), then the rectangle whose
		// client area is `width` x `height` worked out for its styles and
		// menu (SetRect 0x7E14B4 in line) and the window moved to it at
		// (0, 0), repainted.
		Game::hWnd = Platform::Create_Window_Ex(0, ClassName, ClassName, 0x02CA0000, 0, 0, 0, 0, nullptr, nullptr,
			instance, nullptr); // 0xB73550
		LTRBStruct rect{0, 0, width, height}; // esp+0x10
		unsigned const exStyle = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -20)); // GWL_EXSTYLE
		int const menu = Platform::Get_Menu(Game::hWnd) != nullptr ? 1 : 0;
		unsigned const style = static_cast<unsigned>(Platform::Get_Window_Long(Game::hWnd, -16)); // GWL_STYLE
		Platform::Adjust_Window_Rect_Ex(&rect, style, menu, exStyle);
		Platform::Move_Window(Game::hWnd, 0, 0, rect.Right - rect.Left, rect.Bottom - rect.Top, 1);
	} else {
		// A topmost (WS_EX_TOPMOST) popup (WS_POPUP | WS_CLIPCHILDREN) the
		// screen's size (SM_CYSCREEN asked first, then SM_CXSCREEN).
		int const screenHeight = Platform::Get_System_Metrics(1);
		int const screenWidth = Platform::Get_System_Metrics(0);
		Game::hWnd = Platform::Create_Window_Ex(8, ClassName, ClassName, 0x82000000u, 0, 0, screenWidth, screenHeight,
			nullptr, nullptr, instance, nullptr);
	}
	// The window's input method context kept (Unsorted::hIMC) and taken
	// off it.
	Unsorted::hIMC = Platform::Ime_Get_Context(Game::hWnd); // 0xB7355C
	Platform::Ime_Associate_Context(Game::hWnd, nullptr);
	// Quirk kept: shown with SW_SHOWNORMAL whatever `show` is; `show` is
	// only kept, after.
	Platform::Show_Window(Game::hWnd, 1);
	ShowCommand = show;
	Platform::Update_Window(Game::hWnd);
	Platform::Set_Focus(Game::hWnd);
	Platform::Register_Hot_Key(Game::hWnd, 1, 7, 0x4D); // MOD_ALT | MOD_CONTROL | MOD_SHIFT, 'M'
	Platform::Set_Cursor(Platform::Load_Cursor(Game::hInstance, 0x68)); // loaded again
}

// The focus lost. See shell/mainwindow.h. The last call is a tail jump
// (jmp [edx+0x14]) through the mouse read again.
// gamemd 0x7773C0 MainWindow::Focus_Loss() (?)
void MainWindow::Focus_Loss()
{
	Debug::Log("Focus_Loss()\n"); // 0x849E94
	Game::PauseInGameMovie(1); // 0x5BF500
	Audio::HoldPrimary();      // 0x407020
	if (WWMouseClass * const mouse = WWMouseClass::Instance) { // 0x887640
		MouseCaptured = mouse->IsCaptured(); // slot 7; 0xB73560
		Debug::Log("Focus_Loss(): _MouseCaptured = %s\n", MouseCaptured ? "true" : "false"); // 0x849E70; 0x81C5F0, 0x81C5E8
		WWMouseClass::Instance->ReleaseMouse(); // slot 5, the mouse read again
	}
}

// gamemd 0x777420 MainWindow::Focus_Restore() (?)
void MainWindow::Focus_Restore()
{
	Debug::Log("Focus_Restore()\n"); // 0x849ECC
	Audio::ReleasePrimary(); // 0x407040
	Debug::Log("Focus_Restore(): _MouseCaptured = %s\n", MouseCaptured ? "true" : "false"); // 0x849EA4; 0x81C5F0, 0x81C5E8
	// The capture compared with 1 (a byte compare).
	if (WWMouseClass::Instance != nullptr && MouseCaptured && !Unsorted::ArmageddonMode) { // 0x887640; 0xA8ED6B
		WWMouseClass::Instance->CaptureMouse(); // slot 6
	}
	if (!DSurface::WindowedMode) { // 0x89F978
		// Each surface's pointer read again for its call. The fills wait
		// for the 17th frame of a started scenario (0xA8ED5C, 0xA8ED84,
		// compared signed).
		auto const filling = []() { return !Game::ScenarioStarted || Unsorted::CurrentFrame > 16; };
		if (DSurface::Alternate != nullptr) { // 0x887310
			static_cast<DSurface *>(DSurface::Alternate)->RestoreIfLost(); // 0x4BB000
		}
		if (DSurface::Hidden != nullptr) { // 0x88730C
			static_cast<DSurface *>(DSurface::Hidden)->RestoreIfLost();
		}
		if (DSurface::Composite != nullptr && static_cast<DSurface *>(DSurface::Composite)->RestoreIfLost() // 0x88731C
			&& filling()) {
			DSurface::Composite->Fill(0); // slot 6
		}
		if (Game::TileSurface != nullptr && static_cast<DSurface *>(Game::TileSurface)->RestoreIfLost() // 0x8872FC
			&& filling()) {
			Game::TileSurface->Fill(0);
		}
		if (DSurface::Sidebar != nullptr && static_cast<DSurface *>(DSurface::Sidebar)->RestoreIfLost()) { // 0x887300
			SidebarClass::CameosChanged = true; // 0x884B8F, before the frame test
			if (filling()) {
				DSurface::Sidebar->Fill(0);
			}
		}
		if (DSurface::Primary != nullptr && static_cast<DSurface *>(DSurface::Primary)->RestoreIfLost() // 0x887308
			&& filling()) {
			DSurface::Primary->FillRect(DSurface::WindowBounds, 0); // slot 5; 0x886FB0
		}
	}
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
	Platform::Invalidate_Rect(Game::hWnd, nullptr, 0); // 0xB73550; InvalidateRect 0x7E149C
	Game::PauseInGameMovie(0); // 0x5BF500
	if (UI::GetTopDialog() != nullptr) { // 0x775B10, asked three times
		Platform::Set_Active_Window(UI::GetTopDialog()); // SetActiveWindow 0x7E1428
		Platform::Set_Focus(UI::GetTopDialog());         // SetFocus 0x7E13CC
	}
}

// gamemd 0x533F50 MainWindow::Execute_Command(char const *) (?)
void MainWindow::Execute_Command(char const * name)
{
	// The count and the items read for each command (0x87F668, 0x87F65C);
	// the names compared byte for byte (strcmp in line).
	for (int i = 0; i < CommandClass::Array.Count; ++i) {
		if (std::strcmp(CommandClass::Array.Items[i]->GetName(), name) == 0) { // slot 1
			CommandClass::Array.Items[i]->Execute(0); // slot 8
			return;
		}
	}
}

// gamemd 0x7775C0 MainWindow::Main_Window_Procedure(HWND, unsigned, WPARAM, LPARAM)
// The game window's procedure (a __stdcall WNDPROC; not in the ledger's
// function list, so this marker counts for nothing there). See
// shell/mainwindow.h.
std::intptr_t MainWindow::Main_Window_Procedure(void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	// The network's messages: its socket message (slot 14 with -1) or
	// 0x475 go to its window procedure's share (slot 16; the instance read
	// again), then to Windows unless that answers 0.
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		unsigned const socketMessage = WinsockInterfaceClass::Instance->Socket_Message(-1);
		if (message == socketMessage || message == 0x475) {
			if (WinsockInterfaceClass::Instance->Slot_16(window, message, wParam, lParam) == 0) {
				return 0;
			}
			return Platform_DefWindowProc(window, message, static_cast<unsigned long>(wParam), static_cast<long>(lParam)); // 0x7E1394
		}
	}

	// The battlefield's mouse handling (by reference; it changes none of
	// the three).
	unsigned const messageWord = message;
	unsigned const wParamWord = static_cast<unsigned>(wParam);
	int const lParamWord = static_cast<int>(lParam);
	ScrollClass::Instance.WindowMessage(window, messageWord, wParamWord, lParamWord); // 0x6930A0 on 0x87F7E8
	if (Game::hWnd != nullptr) { // 0xB73550
		Platform::Get_Menu(Game::hWnd); // GetMenu 0x7E1404; the answer is not used
	}
	if (OwnerDraw::ServiceIMEMessage(window, message, wParam, lParam)) { // 0x778030
		Debug::Log("Default\n"); // 0x849F14
		return OwnerDraw::IMEResult; // 0xB73570
	}

	switch (message) {
	case WM_SHOWWINDOW:
		return 0;

	case WM_CREATE:
		// CCToolTip's constructor in line (operator new of 0x268 bytes).
		// Modelling: the executable stores null when the allocation fails;
		// new throws here.
		ToolTipManager::GameInstance = new CCToolTip(window); // 0x887368
		break;

	case WM_DESTROY:
		if (ToolTipManager::GameInstance != nullptr) {
			delete ToolTipManager::GameInstance; // slot 0 with 1
			ToolTipManager::GameInstance = nullptr;
		}
		Game::hWnd = nullptr;
		if (Game::ShutdownState != 0) { // 0xA8EDD8
			Game::ShutdownState = 2;
		}
		return 0;

	case WM_MOVE:
		if (DSurface::WindowedMode && WWMouseClass::Instance != nullptr) { // 0x89F978
			WWMouseClass::Instance->Calc_Confining_Rect(); // 0x7B8960
		}
		break;

	case WM_PAINT: {
		WWMouseClass * const mouse = WWMouseClass::Instance;
		if (Game::SpecialDialog == 0 && (DSurface::IsFocused || DSurface::WindowedMode) && mouse != nullptr // 0xA8EDA0, 0xA8ED80
			&& DSurface::Primary != nullptr && DSurface::Hidden != nullptr && DSurface::Composite != nullptr) { // 0x887308, 0x88730C, 0x88731C
			if (Game::ScenarioStarted) { // 0xA8ED5C
				Surface * const composite = DSurface::Composite; // read before the mouse is asked
				DisplayClass::UpdatePrimarySurface(mouse->IsCaptured(), composite, nullptr); // slot 7; 0x4F4780
				ScrollClass::Instance.BlitSidebar(true); // 0x6A70E0 on 0x87F7E8
			} else if (Game::IsMoviePlaying()) { // 0x5C0980
				Game::BlitMovie(); // 0x5C09A0
			} else if (!OwnerDraw::IsWebBrowserVisible()) { // 0x774070
				WWMouseClass * const again = WWMouseClass::Instance; // read again
				Surface * const hidden = DSurface::Hidden;
				DisplayClass::UpdatePrimarySurface(again->IsCaptured(), hidden, nullptr);
			}
		}
		Platform::Validate_Rect(window, nullptr); // ValidateRect 0x7E1478, the whole window
		break;
	}

	case WM_ERASEBKGND:
		return 1;

	case WM_ACTIVATEAPP: {
		if (window != Game::hWnd) {
			return 0;
		}
		bool const active = wParam != 0;
		if (DSurface::IsFocused == active) {
			return 0;
		}
		DSurface::IsFocused = active;
		if (!active) {
			Focus_Loss(); // 0x7773C0's steps in line
			Debug::Log("Focus lost\n"); // 0x849F08
		} else {
			Focus_Restore(); // 0x777420
			Debug::Log("Focus gained\n"); // 0x849EF8
		}
		MSEngine::RedrawPending = true; // 0x8A00A0
		return 0;
	}

	case WM_SYSCOMMAND:
		// Quirk kept: wParam is compared whole (its low four bits are not
		// masked off as Windows asks).
		switch (wParam) {
		case 0xF020: // SC_MINIMIZE
			Minimized = true; // 0xA8ED81
			break;
		case 0xF120: // SC_RESTORE
			Minimized = false;
			break;
		case 0xF060: // SC_CLOSE: not handed on
		case 0xF140: // SC_SCREENSAVE: not handed on
			return 0;
		default:
			break;
		}
		break;

	case WM_RBUTTONUP:
		ScrollClass::Instance.unknown_byte_554C = false; // 0x884D34
		break;

	case WM_MOUSEWHEEL:
		if (!WheelBusy) { // 0xB73561
			WheelBusy = true;
			// The wheel's turn: the high word of wParam, signed.
			Execute_Command(static_cast<short>(static_cast<std::uint32_t>(wParam) >> 16) < 0 ? "SidebarDown" : "SidebarUp"); // 0x82767C, 0x82764C
			WheelBusy = false;
		}
		break;

	case WM_MOVING:
		return Game::OnWindowMoving(reinterpret_cast<LTRBStruct *>(lParam)) ? 1 : 0; // 0x776D80, its byte

	default:
		break;
	}

	// The keyboard and mouse buttons into the input queue (the instance is
	// not checked for null).
	if (InputManagerClass::Instance->Message_Handler(window, message, static_cast<unsigned>(wParam), static_cast<long>(lParam))) { // 0x54F790 on 0x87F770
		return 0;
	}
	if (message == WM_IME_CHAR) {
		// FIX IMEResultBound: the executable appends past the end of
		// IMEResultString (into IMECompositionString); this drops a
		// character that would not fit with its terminator (in
		// Append_IME_Char).
		Append_IME_Char(wParam, lParam);
		return 0;
	}
	return Platform_DefWindowProc(window, message, static_cast<unsigned long>(wParam), static_cast<long>(lParam));
}
