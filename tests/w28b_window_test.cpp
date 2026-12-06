// The window shims' Windows paths (wave 28b): platform/window.h (the
// message, dialog, box and kernel object calls), windowops.h, windowtext.h,
// windowtree.h, redrawwindow.h, postmessage.h, dialogcontrol.h,
// mainwindowshims.h, ui/dialogshims.h, ui/ownerdrawshims.h, the WOL
// check box pair (wol/setupprocs.h) and the procedure trampolines
// (platform/windowprocedures.h). On Windows each default (no handler) is
// checked against what the API answers directly or the effect it leaves
// (a window, a message, a kernel object), on this test's own windows,
// resources (w28b_window_test.rc) and temporary directory, all cleaned up.
// On the host the host's answers. Expected values by hand.
#include "platform/dialogcontrol.h"
#include "platform/mainwindowshims.h"
#include "platform/postmessage.h"
#include "platform/redrawwindow.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowprocedures.h"
#include "platform/windowtext.h"
#include "platform/windowtree.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ownerdrawshims.h"
#include "wol/setupprocs.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <imm.h>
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

void * Fake_Window(void *, int)
{
	return reinterpret_cast<void *>(0x1234);
}

std::intptr_t Answer_77(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 77;
}

// A handler a test installs still answers first.
void TestHandlersFirst()
{
	Platform::DialogItemHandler = Fake_Window;
	Platform::SendMessageHandler = Answer_77;
	Check("handlers: GetDlgItem's", Platform::Get_Dialog_Item(nullptr, 5) == reinterpret_cast<void *>(0x1234));
	Check("handlers: SendDlgItemMessage through both", Platform::Send_Dialog_Item_Message(nullptr, 5, 1, 2, 3) == 77);
	Check("handlers: the WOL check box through them", WOL::Is_Dlg_Button_Checked(nullptr, 5) == 77);
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

// The owner-draw procedures by the executable's addresses (both builds).
void TestProcedureTable()
{
	Check("procedures: NewEdit's by 0x60D520",
		Platform::Converted_Procedure_At(OwnerDraw::NewEditDefaultHandler) == &OwnerDraw::NewEditDefaultHandlerProc);
	Check("procedures: DefaultHandler's by 0x610CA0",
		Platform::Converted_Procedure_At(OwnerDraw::DefaultHandler) == &OwnerDraw::DefaultHandlerProc);
	Check("procedures: none at another address", Platform::Converted_Procedure_At(0x401000) == nullptr);
}

#ifdef _WIN32

int Created = 0;

std::intptr_t Test_Window_Proc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == WM_CREATE) {
		++Created;
	}
	if (message == WM_USER + 1) {
		return static_cast<std::intptr_t>(wParam) + lParam;
	}
	return ::DefWindowProcA(static_cast<HWND>(window), message, wParam, lParam);
}

std::intptr_t Second_Proc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == WM_USER + 1) {
		return static_cast<std::intptr_t>(wParam) * lParam;
	}
	return ::DefWindowProcA(static_cast<HWND>(window), message, wParam, lParam);
}

std::intptr_t InitParam = 0;

std::intptr_t Test_Dialog_Proc(void *, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (message == WM_INITDIALOG) {
		InitParam = lParam;
		return 1;
	}
	return 0;
}

int Enumerated = 0;
std::intptr_t EnumeratedParam = 0;

int Count_Child(void *, std::intptr_t param)
{
	++Enumerated;
	EnumeratedParam = param;
	return 1;
}

void const * FilterSaw = nullptr;

int Test_Filter(void const * pointers)
{
	FilterSaw = pointers;
	return 0x55;
}

// Ends the message box the test opened (its modal loop runs this thread's
// timers).
void CALLBACK Close_Box(HWND, UINT, UINT_PTR id, DWORD)
{
	HWND const box = ::FindWindowA("#32770", "W28B box");
	if (box != nullptr) {
		::PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
		::KillTimer(nullptr, id);
	}
}

DWORD WINAPI Watchdog(void *)
{
	::Sleep(90000);
	std::printf("FAIL watchdog: the test hung\n");
	std::fflush(stdout);
	::ExitProcess(3);
}

bool Same(LTRBStruct const & a, RECT const & b)
{
	return a.Left == b.left && a.Top == b.top && a.Right == b.right && a.Bottom == b.bottom;
}

void * Id(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(id));
}

void TestKernelObjects()
{
	char name[64];
	std::snprintf(name, sizeof(name), "OpenYR-RE-test-w28b-%lu", ::GetCurrentProcessId());
	unsigned error = 99;
	void * const mutex = Platform::Create_Mutex(name, &error);
	Check("CreateMutexA: made", mutex != nullptr && error == 0);
	void * const again = Platform::Create_Mutex(name, &error);
	Check("CreateMutexA: one of that name was there (ERROR_ALREADY_EXISTS)", again != nullptr && error == ERROR_ALREADY_EXISTS);
	void * const opened = Platform::Open_Mutex(name);
	Check("OpenMutexA: found", opened != nullptr);
	Check("WaitForSingleObject: the mutex taken", Platform::Wait_For_Object(opened, 0) == WAIT_OBJECT_0);
	::ReleaseMutex(static_cast<HANDLE>(opened));
	Platform::Close_Handle(opened);
	Platform::Close_Handle(again);
	Platform::Close_Handle(mutex);
	Check("OpenMutexA: gone with its handles", Platform::Open_Mutex(name) == nullptr);

	std::strcat(name, "-event");
	Check("OpenEventA: none of that name", Platform::Open_Event(name) == nullptr);
	HANDLE const event = ::CreateEventA(nullptr, TRUE, FALSE, name);
	void * const openedEvent = Platform::Open_Event(name);
	Check("OpenEventA: found", openedEvent != nullptr);
	Check("SetEvent: done", Platform::Set_Event(openedEvent));
	Check("SetEvent: the event signalled", ::WaitForSingleObject(event, 0) == WAIT_OBJECT_0);
	Platform::Close_Handle(openedEvent);
	::CloseHandle(event);

	HANDLE const section = ::CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, nullptr);
	void * const view = Platform::Map_Shared_Section(reinterpret_cast<std::intptr_t>(section));
	Check("MapViewOfFileEx: mapped", view != nullptr);
	void * const other = ::MapViewOfFile(section, FILE_MAP_READ, 0, 0, 0);
	if (view != nullptr && other != nullptr) {
		std::strcpy(static_cast<char *>(view), "shared");
		Check("MapViewOfFileEx: the section's memory", std::strcmp(static_cast<char const *>(other), "shared") == 0);
	}
	Check("UnmapViewOfFile: let go", Platform::Unmap_Shared_Section(view));
	::UnmapViewOfFile(other);
	::CloseHandle(section);

	char before[MAX_PATH];
	char temp[MAX_PATH];
	char here[MAX_PATH];
	::GetCurrentDirectoryA(MAX_PATH, before);
	::GetTempPathA(MAX_PATH, temp);
	std::string const directory = std::string(temp) + "w28b_window_" + std::to_string(::GetCurrentProcessId());
	::CreateDirectoryA(directory.c_str(), nullptr);
	Check("SetCurrentDirectoryA: done", Platform::Set_Current_Directory(directory.c_str()) != 0);
	::GetCurrentDirectoryA(MAX_PATH, here);
	Check("SetCurrentDirectoryA: there", _stricmp(here, directory.c_str()) == 0);
	::SetCurrentDirectoryA(before);
	::RemoveDirectoryA(directory.c_str());

	LPTOP_LEVEL_EXCEPTION_FILTER const original = ::SetUnhandledExceptionFilter(nullptr);
	::SetUnhandledExceptionFilter(original);
	Platform::Set_Unhandled_Exception_Filter(&Test_Filter);
	LPTOP_LEVEL_EXCEPTION_FILTER const installed = ::SetUnhandledExceptionFilter(original);
	Check("SetUnhandledExceptionFilter: remembered", Platform::Exception_Filter() == &Test_Filter);
	Check("SetUnhandledExceptionFilter: a trampoline given", installed != nullptr && installed != original);
	if (installed != nullptr && installed != original) {
		EXCEPTION_POINTERS pointers{};
		Check("SetUnhandledExceptionFilter: it hands on", installed(&pointers) == 0x55 && FilterSaw == &pointers);
	}
	Platform::Set_Unhandled_Exception_Filter(nullptr);
	::SetUnhandledExceptionFilter(original);
}

void TestResources(HMODULE module)
{
	void * const found = Platform::Find_Resource(module, MAKEINTRESOURCEA(501), RT_RCDATA);
	Check("FindResourceA: found", found != nullptr && found == ::FindResourceA(module, MAKEINTRESOURCEA(501), RT_RCDATA));
	void * const loaded = Platform::Load_Resource(module, found);
	char const * const data = static_cast<char const *>(Platform::Lock_Resource(loaded));
	Check("LoadResource, LockResource: the bytes", data != nullptr && std::memcmp(data, "w28b-resource", 13) == 0);
	Check("FindResourceA: none of that id", Platform::Find_Resource(module, MAKEINTRESOURCEA(502), RT_RCDATA) == nullptr);
	Check("LoadIconA: the system's icon", Platform::Load_Icon(nullptr, 32512) == ::LoadIconA(nullptr, IDI_APPLICATION));
	HCURSOR const arrow = ::LoadCursorA(nullptr, IDC_ARROW);
	Check("LoadCursorA: the system's arrow", Platform::Load_Cursor(nullptr, 32512) == arrow && arrow != nullptr);
	Check("LoadIconA: none in this module", Platform::Load_Icon(module, 0x5D) == nullptr);
	HCURSOR const cross = ::LoadCursorA(nullptr, IDC_CROSS);
	HCURSOR const old = ::SetCursor(arrow);
	Check("SetCursor: the one before", Platform::Set_Cursor(cross) == arrow);
	Check("SetCursor: set", ::GetCursor() == cross);
	::SetCursor(old);
	Platform::Init_Common_Controls();
	Check("InitCommonControls: comctl32 there", ::GetModuleHandleA("comctl32.dll") != nullptr);
	Check("GetStockObject", Platform::Get_Stock_Object(BLACK_BRUSH) == ::GetStockObject(BLACK_BRUSH));
	Check("GetDriveTypeA", Platform::Get_Drive_Type("c:\\") == ::GetDriveTypeA("c:\\")
		&& Platform::Get_Drive_Type("c:\\") != DRIVE_NO_ROOT_DIR);
	unsigned const tick = Platform::Get_Tick_Count();
	Check("GetTickCount", ::GetTickCount() - tick < 1000);
}

void TestWindows(HMODULE module)
{
	Platform::WindowClass windowClass;
	windowClass.Style = CS_HREDRAW | CS_VREDRAW;
	windowClass.Procedure = reinterpret_cast<std::uintptr_t>(&Test_Window_Proc);
	windowClass.Instance = module;
	windowClass.ClassName = "W28BWindow";
	Check("RegisterClassA: registered", Platform::Register_Class(&windowClass) != 0);
	void * const window = Platform::Create_Window_Ex(0, "W28BWindow", "W28B title", WS_OVERLAPPEDWINDOW, 10, 20, 300,
		200, nullptr, nullptr, module, nullptr);
	HWND const hwnd = static_cast<HWND>(window);
	Check("CreateWindowExA: made, the procedure called", window != nullptr && ::IsWindow(hwnd) && Created == 1);
	if (window == nullptr) {
		return;
	}
	Check("SendMessageA: through the trampoline", Platform::Send_Message(window, WM_USER + 1, 5, 7) == 12);
	std::uintptr_t const system = static_cast<std::uintptr_t>(::GetWindowLongA(hwnd, GWL_WNDPROC));
	Check("RegisterClassA: the system holds a trampoline",
		system != windowClass.Procedure && Platform::Game_Procedure(system) == windowClass.Procedure);
	Check("GetWindowLongA: the procedure by the game's name",
		static_cast<std::uintptr_t>(Platform::Get_Window_Long(window, GWL_WNDPROC)) == windowClass.Procedure);
	Check("GetWindowLongA: the style", Platform::Get_Window_Long(window, GWL_STYLE) == ::GetWindowLongA(hwnd, GWL_STYLE));
	std::intptr_t const old = Platform::Set_Window_Long(window, GWL_WNDPROC, reinterpret_cast<std::intptr_t>(&Second_Proc));
	Check("SetWindowLongA: the procedure before by its name", static_cast<std::uintptr_t>(old) == windowClass.Procedure);
	Check("SetWindowLongA: the new procedure answers", Platform::Send_Message(window, WM_USER + 1, 5, 7) == 35);
	Check("CallWindowProcA: the old one, by its name",
		Platform::Call_Window_Proc(windowClass.Procedure, window, WM_USER + 1, 5, 7) == 12);
	Check("SetWindowLongA: put back",
		Platform::Set_Window_Long(window, GWL_WNDPROC, old) == reinterpret_cast<std::intptr_t>(&Second_Proc));
	Check("SetWindowLongA: a word", Platform::Set_Window_Long(window, GWL_USERDATA, 1234) == 0
		&& ::GetWindowLongA(hwnd, GWL_USERDATA) == 1234);

	std::uintptr_t const owner = Platform::System_Procedure(OwnerDraw::DefaultHandler);
	Check("System_Procedure: an owner-draw procedure's trampoline", owner != 0 && owner != OwnerDraw::DefaultHandler
		&& Platform::Game_Procedure(owner) == OwnerDraw::DefaultHandler
		&& Platform::System_Procedure(OwnerDraw::DefaultHandler) == owner);
	std::uintptr_t const defaultProc =
		reinterpret_cast<std::uintptr_t>(::GetProcAddress(::GetModuleHandleA("user32.dll"), "DefWindowProcA"));
	Check("System_Procedure: the system's own as it is", Platform::System_Procedure(defaultProc) == defaultProc
		&& Platform::Game_Procedure(defaultProc) == defaultProc);

	char text[32] = {};
	Check("GetWindowTextA", Platform::Get_Window_Text(window, text, sizeof(text)) == 10 && std::strcmp(text, "W28B title") == 0);
	Check("GetClassNameA", Platform::Get_Class_Name(window, text, sizeof(text)) == 10 && std::strcmp(text, "W28BWindow") == 0);
	Check("FindWindowA", Platform::Find_Window("W28BWindow", "W28B title") == window);
	Check("FindWindowA: none", Platform::Find_Window("W28BNoSuchClass", nullptr) == nullptr);

	Check("ShowWindow: hidden before", Platform::Show_Window(window, SW_SHOW) == 0);
	Check("IsWindowVisible", Platform::Is_Window_Visible(window) != 0 && ::IsWindowVisible(hwnd));
	Check("SetWindowPos", Platform::Set_Window_Pos(window, nullptr, 30, 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER) != 0);
	RECT native{};
	::GetWindowRect(hwnd, &native);
	Check("SetWindowPos: moved", native.left == 30 && native.top == 40);
	Check("MoveWindow", Platform::Move_Window(window, 50, 60, 320, 240, 1) != 0);
	LTRBStruct rect{};
	Check("GetWindowRect", Platform::Get_Window_Rect(window, &rect) != 0 && ::GetWindowRect(hwnd, &native) && Same(rect, native)
		&& rect.Left == 50 && rect.Right - rect.Left == 320);
	Check("GetClientRect", Platform::Get_Client_Rect(window, &rect) != 0 && ::GetClientRect(hwnd, &native) && Same(rect, native));
	Point2D point{3, 4};
	POINT nativePoint{3, 4};
	::ClientToScreen(hwnd, &nativePoint);
	Check("ClientToScreen", Platform::Client_To_Screen(window, &point) != 0 && point.X == nativePoint.x && point.Y == nativePoint.y);
	Check("ScreenToClient", Platform::Screen_To_Client(window, &point) != 0 && point.X == 3 && point.Y == 4);
	LTRBStruct adjusted{0, 0, 640, 480};
	RECT nativeAdjusted{0, 0, 640, 480};
	::AdjustWindowRectEx(&nativeAdjusted, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_APPWINDOW);
	Check("AdjustWindowRectEx", Platform::Adjust_Window_Rect_Ex(&adjusted, WS_OVERLAPPEDWINDOW, 0, WS_EX_APPWINDOW) != 0
		&& Same(adjusted, nativeAdjusted) && adjusted.Left < 0);
	Check("GetSystemMetrics", Platform::Get_System_Metrics(SM_CXSCREEN) == ::GetSystemMetrics(SM_CXSCREEN)
		&& Platform::Get_System_Metrics(SM_CYFULLSCREEN) == ::GetSystemMetrics(SM_CYFULLSCREEN));
	Check("GetMenu: none", Platform::Get_Menu(window) == nullptr);

	void * const check = Platform::Create_Window_Ex(0, "BUTTON", "c", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
		0, 0, 50, 20, window, Id(1001), module, nullptr);
	void * const push = Platform::Create_Window_Ex(0, "BUTTON", "p", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 60, 0, 50, 20,
		window, Id(1002), module, nullptr);
	Check("CreateWindowExA: children", check != nullptr && push != nullptr);
	Check("EnumChildWindows: each child, the parameter", Platform::Enum_Child_Windows(window, &Count_Child, 66) != 0
		&& Enumerated == 2 && EnumeratedParam == 66);
	Check("GetParent", Platform::Get_Parent(check) == window);
	Check("GetDlgCtrlID", Platform::Get_Dialog_Control_Id(push) == 1002);
	Check("GetDlgItem", Platform::Get_Dialog_Item(window, 1001) == check);
	Check("GetWindow: the first child", Platform::Get_Window(window, GW_CHILD) == ::GetWindow(hwnd, GW_CHILD));
	Check("SendDlgItemMessageA: checked", Platform::Send_Dialog_Item_Message(window, 1001, BM_SETCHECK, BST_CHECKED, 0) == 0
		&& ::IsDlgButtonChecked(hwnd, 1001) == BST_CHECKED);
	Check("WOL::Is_Dlg_Button_Checked", WOL::Is_Dlg_Button_Checked(window, 1001) == BST_CHECKED);
	Check("WOL::Check_Dlg_Button", WOL::Check_Dlg_Button(window, 1001, 0) == 1 && ::IsDlgButtonChecked(hwnd, 1001) == 0);
	Check("EnableWindow: enabled before", Platform::Enable_Window(push, 0) == 0);
	Check("IsWindowEnabled: disabled", Platform::Is_Window_Enabled(push) == 0 && Platform::Is_Window_Enabled(check) != 0);
	Platform::Enable_Window(push, 1);
	::SetFocus(hwnd);
	Check("SetFocus: the one before", Platform::Set_Focus(check) == window);
	Check("GetFocus", Platform::Get_Focus() == check && ::GetFocus() == static_cast<HWND>(check));
	Check("GetNextDlgTabItem", Platform::Get_Next_Dialog_Tab_Item(window, check, 0)
		== ::GetNextDlgTabItem(hwnd, static_cast<HWND>(check), FALSE));
	Check("ChildWindowFromPointEx", Platform::Child_Window_From_Point(window, Point2D{70, 5}, CWP_SKIPINVISIBLE) == push);
	Check("ChildWindowFromPointEx: the parent itself", Platform::Child_Window_From_Point(window, Point2D{200, 150}, 0) == window);
	Check("SetWindowContextHelpId, GetWindowContextHelpId",
		::SetWindowContextHelpId(hwnd, 77) && Platform::Get_Window_Context_Help_Id(window) == 77);
	Check("ImmGetContext", Platform::Ime_Get_Context(window) == reinterpret_cast<void *>(::ImmGetContext(hwnd)));

	::UpdateWindow(hwnd);
	Check("InvalidateRect", Platform::Invalidate_Rect(window, nullptr, 1) != 0);
	Check("GetUpdateRect: waiting", Platform::Get_Update_Rect(window, &rect, 0) != 0 && rect.Right > 0);
	Check("ValidateRect", Platform::Validate_Rect(window, nullptr) != 0);
	Check("GetUpdateRect: nothing", Platform::Get_Update_Rect(window, &rect, 0) == 0);
	Check("RedrawWindow", Platform::Redraw_Window(window, nullptr, nullptr, RDW_INVALIDATE) != 0
		&& ::GetUpdateRect(hwnd, nullptr, FALSE));
	Check("UpdateWindow: painted", Platform::Update_Window(window) != 0 && !::GetUpdateRect(hwnd, nullptr, FALSE));
	Check("LockWindowUpdate", Platform::Lock_Window_Update(window) != 0 && Platform::Lock_Window_Update(nullptr) != 0);
	Check("BringWindowToTop", Platform::Bring_Window_To_Top(window) != 0);
	Platform::Set_Foreground_Window(window);
	Platform::Set_Active_Window(window);
	Check("GetActiveWindow", Platform::Get_Active_Window() == ::GetActiveWindow());
	::GetWindowRect(hwnd, &native);
	Check("WindowFromPoint", Platform::Window_From_Point(Point2D{native.left + 5, native.top + 5})
		== ::WindowFromPoint(POINT{native.left + 5, native.top + 5}));

	Check("PostMessageA: queued", Platform::Post_Message(window, WM_USER + 2, 3, 4) != 0);
	Platform::Message message;
	Check("PeekMessageA (a window): the message", Platform::Peek_Window_Message(&message, window, WM_USER + 2, WM_USER + 2, 1) != 0
		&& message.Window == window && message.Id == WM_USER + 2 && message.WParam == 3 && message.LParam == 4);
	Check("PeekMessageA (a window): taken off", Platform::Peek_Window_Message(&message, window, WM_USER + 2, WM_USER + 2, 1) == 0);
	::PostThreadMessageA(::GetCurrentThreadId(), 0x400, 9, 10);
	Check("PeekMessageA (the thread): left on", Platform::Peek_Message(&message, 0x400, 0x400, false) && message.WParam == 9);
	Check("PeekMessageA (the thread): taken", Platform::Peek_Message(&message, 0x400, 0x400, true) && message.LParam == 10);
	Check("PeekMessageA (the thread): none left", !Platform::Peek_Message(&message, 0x400, 0x400, true));

	void * const dialog = Platform::Create_Dialog_Param(module, MAKEINTRESOURCEA(600), window, &Test_Dialog_Proc, 4321);
	Check("CreateDialogParamA: made, WM_INITDIALOG's parameter", dialog != nullptr && InitParam == 4321);
	if (dialog != nullptr) {
		Check("CreateDialogParamA: its check box", Platform::Get_Dialog_Item(dialog, 1001) == ::GetDlgItem(static_cast<HWND>(dialog), 1001)
			&& ::GetDlgItem(static_cast<HWND>(dialog), 1001) != nullptr);
		WOL::Check_Dlg_Button(dialog, 1001, 1);
		Check("WOL: the dialog's box", ::IsDlgButtonChecked(static_cast<HWND>(dialog), 1001) == 1
			&& WOL::Is_Dlg_Button_Checked(dialog, 1001) == 1);
		Check("SetWindowLongA: DWL_USER", Platform::Set_Window_Long(dialog, 8, 55) == 0 && Platform::Get_Window_Long(dialog, 8) == 55);
		Check("DestroyWindow: the dialog", Platform::Destroy_Window(dialog) != 0 && !::IsWindow(static_cast<HWND>(dialog)));
	}
	HRSRC const resource = ::FindResourceA(module, MAKEINTRESOURCEA(600), RT_DIALOG);
	void const * const dialogTemplate = ::LockResource(::LoadResource(module, resource));
	void * const indirect = Platform::Create_Dialog_Indirect(module, dialogTemplate, window, &Test_Dialog_Proc, 99);
	Check("CreateDialogIndirectParamA: made, its parameter", indirect != nullptr && InitParam == 99);
	Platform::Destroy_Window(indirect);

	::SetTimer(nullptr, 0, 50, &Close_Box);
	Check("MessageBoxA: the system's box, ended by the test", Platform::Message_Box(window, "text", "W28B box", MB_OKCANCEL) == IDCANCEL);
	::SetTimer(nullptr, 0, 50, &Close_Box);
	Platform::MessageBoxParams params;
	params.Size = sizeof(MSGBOXPARAMSA);
	params.Owner = window;
	params.Text = "text";
	params.Caption = "W28B box";
	params.Style = MB_OKCANCEL;
	Check("MessageBoxIndirectA: the system's box", Platform::Message_Box_Indirect(&params) == IDCANCEL);

	Check("DestroyWindow", Platform::Destroy_Window(window) != 0 && !::IsWindow(hwnd) && !::IsWindow(static_cast<HWND>(check)));
	::UnregisterClassA("W28BWindow", module);
}

void TestWindowsPaths()
{
	HANDLE const watchdog = ::CreateThread(nullptr, 0, &Watchdog, nullptr, 0, nullptr);
	HMODULE const module = ::GetModuleHandleA(nullptr);
	TestKernelObjects();
	TestResources(module);
	TestWindows(module);
	LTRBStruct out{};
	LTRBStruct const a{0, 0, 10, 10};
	LTRBStruct const b{5, 5, 20, 20};
	Check("IntersectRect", Platform::Intersect_Rect(&out, &a, &b) == 1 && out.Left == 5 && out.Right == 10);
	::TerminateThread(watchdog, 0);
	::CloseHandle(watchdog);
}

#else

std::intptr_t Never(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

int Never_Child(void *, std::intptr_t)
{
	return 1;
}

int Never_Filter(void const *)
{
	return 0;
}

// The host: no system; each default as its header says.
void TestHostPaths()
{
	Platform::Message message;
	unsigned error = 9;
	Check("host: no section", Platform::Map_Shared_Section(1) == nullptr && !Platform::Unmap_Shared_Section(&error));
	Check("host: no messages", !Platform::Peek_Message(&message, 0, 0, true) && Platform::Peek_Window_Message(&message, nullptr, 0, 0, 1) == 0);
	Check("host: a mutex nobody made", Platform::Create_Mutex("m", &error) != nullptr && error == 0);
	Check("host: no event", Platform::Open_Event("e") == nullptr && !Platform::Set_Event(nullptr));
	Platform::Close_Handle(nullptr);
	Check("host: no dialogs", Platform::Get_Dialog_Item(nullptr, 1) == nullptr && Platform::Show_Window(nullptr, 5) == 0
		&& Platform::Send_Message(nullptr, 1, 2, 3) == 0 && Platform::Send_Dialog_Item_Message(nullptr, 1, 2, 3, 4) == 0);
	Platform::MessageBoxParams params;
	Check("host: IDOK", Platform::Message_Box(nullptr, "t", "c", 0) == 1 && Platform::Message_Box_Indirect(&params) == 1);
	Check("host: no mutex, a wait ends", Platform::Open_Mutex("m") == nullptr && Platform::Wait_For_Object(nullptr, 5) == 0);
	Check("host: no window found", Platform::Find_Window("c", nullptr) == nullptr);
	Check("host: the directory left", Platform::Set_Current_Directory("/nonexistent") == 1);
	Platform::Set_Unhandled_Exception_Filter(&Never_Filter);
	Check("host: the filter remembered", Platform::Exception_Filter() == &Never_Filter);
	Platform::Set_Unhandled_Exception_Filter(nullptr);

	LTRBStruct rect{1, 2, 3, 4};
	Point2D point{5, 6};
	Check("host windowops: nothing", Platform::Invalidate_Rect(nullptr, nullptr, 1) == 0 && Platform::Get_Drive_Type("c:\\") == 1
		&& Platform::Get_System_Metrics(0x10) == 0 && Platform::Get_Client_Rect(nullptr, &rect) == 0 && rect.Left == 1
		&& Platform::Client_To_Screen(nullptr, &point) == 0 && Platform::Set_Window_Pos(nullptr, nullptr, 0, 0, 0, 0, 0) == 0
		&& Platform::Update_Window(nullptr) == 0 && Platform::Set_Foreground_Window(nullptr) == 0
		&& Platform::Get_Active_Window() == nullptr && Platform::Set_Active_Window(nullptr) == nullptr
		&& Platform::Get_Window_Long(nullptr, -8) == 0 && Platform::Get_Window_Rect(nullptr, &rect) == 0
		&& Platform::Find_Resource(nullptr, "n", "t") == nullptr && Platform::Load_Resource(nullptr, nullptr) == nullptr
		&& Platform::Lock_Resource(nullptr) == nullptr && Platform::Get_Menu(nullptr) == nullptr
		&& Platform::Adjust_Window_Rect_Ex(&rect, 0, 0, 0) == 0 && rect.Right == 3
		&& Platform::Move_Window(nullptr, 0, 0, 1, 1, 1) == 0 && Platform::Enum_Child_Windows(nullptr, &Never_Child, 0) == 0
		&& Platform::Create_Dialog_Indirect(nullptr, nullptr, nullptr, &Never, 0) == nullptr
		&& Platform::Destroy_Window(nullptr) == 0 && Platform::Set_Focus(nullptr) == nullptr
		&& Platform::Set_Window_Long(nullptr, 8, 1) == 0 && Platform::Enable_Window(nullptr, 1) == 0
		&& Platform::Win_Help(nullptr, "f", 8, 0) == 0 && Platform::Get_Window_Context_Help_Id(nullptr) == 0);
	char text[8] = "x";
	Check("host: no title, no parent", Platform::Get_Window_Text(nullptr, text, 8) == 0 && text[0] == 'x'
		&& Platform::Get_Parent(nullptr) == nullptr && Platform::Is_Window_Visible(nullptr) == 0
		&& Platform::Redraw_Window(nullptr, nullptr, nullptr, 1) == 0 && Platform::Post_Message(nullptr, 1, 2, 3) == 0
		&& Platform::Get_Dialog_Control_Id(nullptr) == 0);
	Platform::Init_Common_Controls();
	Check("host: no icons, no IME, no hot key", Platform::Load_Icon(nullptr, 1) == nullptr && Platform::Load_Cursor(nullptr, 1) == nullptr
		&& Platform::Ime_Get_Context(nullptr) == nullptr && Platform::Register_Hot_Key(nullptr, 1, 1, 'Q') == 0
		&& Platform::Set_Cursor(nullptr) == nullptr);
	Platform::WindowClass windowClass;
	Check("host dialogshims", Platform::Is_Window_Enabled(nullptr) == 1 && Platform::Validate_Rect(nullptr, nullptr) == 1
		&& Platform::Get_Class_Name(nullptr, text, 8) == 0 && text[0] == '\0' && Platform::Register_Class(&windowClass) == 0
		&& Platform::Create_Window_Ex(0, "c", nullptr, 0, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr) == nullptr
		&& Platform::Create_Dialog_Param(nullptr, "d", nullptr, &Never, 0) == nullptr
		&& Platform::Child_Window_From_Point(nullptr, point, 1) == nullptr && Platform::Get_Stock_Object(4) == nullptr
		&& Platform::Call_Window_Proc(0x610CA0, nullptr, 1, 2, 3) == 0
		&& Platform::Get_Next_Dialog_Tab_Item(nullptr, nullptr, 0) == nullptr);
	Check("host ownerdrawshims", Platform::Get_Update_Rect(nullptr, &rect, 0) == 0 && rect.Right == 0
		&& Platform::Get_Window(nullptr, 5) == nullptr && Platform::Get_Focus() == nullptr
		&& Platform::Lock_Window_Update(nullptr) == 1 && Platform::Bring_Window_To_Top(nullptr) == 1
		&& Platform::Window_From_Point(point) == nullptr && Platform::Screen_To_Client(nullptr, &point) == 1 && point.X == 5
		&& Platform::Create_Solid_Brush(0) == nullptr);
	LTRBStruct out{};
	LTRBStruct const a{0, 0, 10, 10};
	LTRBStruct const b{5, 5, 20, 20};
	Check("host IntersectRect", Platform::Intersect_Rect(&out, &a, &b) == 1 && out.Left == 5 && out.Right == 10);
	Check("host procedures: as they are", Platform::System_Procedure(0x610CA0) == 0x610CA0 && Platform::Game_Procedure(7) == 7);
	Check("host WOL: unchecked", WOL::Is_Dlg_Button_Checked(nullptr, 1) == 0 && WOL::Check_Dlg_Button(nullptr, 1, 1) == 1);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
	TestProcedureTable();
#ifdef _WIN32
	TestWindowsPaths();
#else
	TestHostPaths();
#endif
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28b_window_test: all passed\n");
	return 0;
}
