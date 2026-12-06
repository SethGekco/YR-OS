// The input shims' Windows paths (wave 28b): platform/keyboard.h,
// mouse.h, wintimer.h, ime.h, imestatus.h, dragimage.h and the hot key of
// mainwindowshims.h. On Windows each default is checked against what the
// API answers directly or the effect it leaves (the thread's key state,
// the cursor's display count, the capture, a WM_TIMER, the input method's
// open status, the drag image), on this test's own window, all cleaned
// up; a state a test sets still answers first. On the host the host's
// stand-ins. Expected values by hand.
#include "platform/dragimage.h"
#include "platform/ime.h"
#include "platform/imestatus.h"
#include "platform/keyboard.h"
#include "platform/mainwindowshims.h"
#include "platform/mouse.h"
#include "platform/wintimer.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <commctrl.h>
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

unsigned Map_Seven(unsigned, unsigned)
{
	return 7;
}

void TestHandlersAndStates()
{
	Platform::Keyboard_MapVirtualKeyHandler = Map_Seven;
	Check("handlers: MapVirtualKeyA's", Platform::Keyboard_MapVirtualKey('A', 0) == 7);
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_AsyncStates[0x41] = static_cast<short>(0x8001);
	Check("states: a key a test pressed", Platform::Keyboard_GetAsyncKeyState(0x41) == static_cast<short>(0x8001));
	Platform::Keyboard_AsyncStates[0x41] = 0;
	Platform::Keyboard_SyncStates[0x42] = static_cast<short>(0x8000);
	Check("states: a key a test holds", Platform::Keyboard_GetKeyState(0x42) == static_cast<short>(0x8000));
	Platform::Keyboard_SyncStates[0x42] = 0;
	Platform::Keyboard_SwapButtons = 1;
	Check("states: buttons a test swapped", Platform::Keyboard_GetSwapButtonMetric() == 1);
	Platform::Keyboard_SwapButtons = 0;
	Platform::Cursor_ScreenPosition = Point2D{3, 4};
	Point2D point{};
	Check("states: a cursor a test placed", Platform::Get_Cursor_Pos(&point) == 1 && point.X == 3 && point.Y == 4
		&& Platform::Cursor_ClientPosition(nullptr).Y == 4);
	Platform::Cursor_ScreenPosition = Point2D{};
	Platform::Mouse_CaptureWindow = reinterpret_cast<void *>(0x1234);
	Check("states: a capture a test made up", Platform::Mouse_GetCapture() == reinterpret_cast<void *>(0x1234));
	Platform::Mouse_CaptureWindow = nullptr;
	Platform::Mouse_Lock();
	Check("states: the mouse lock counted", Platform::Mouse_LockDepth == 1 && Platform::Mouse_LocksTaken == 1);
	Platform::Mouse_Unlock();
	Check("states: the mouse lock given back", Platform::Mouse_LockDepth == 0);
}

// A count a test writes stands for the system from then on (last: it
// stays so).
void TestCursorCountByTest()
{
	Platform::Mouse_CursorDisplayCount = 5;
	Check("states: a display count a test set", Platform::Mouse_ShowCursor(true) == 6 && Platform::Mouse_ShowCursor(false) == 5
		&& Platform::Mouse_CursorDisplayCount == 5);
}

#ifdef _WIN32

DWORD WINAPI Watchdog(void *)
{
	::Sleep(60000);
	std::printf("FAIL watchdog: the test hung\n");
	std::fflush(stdout);
	::ExitProcess(3);
}

void TestKeyboard()
{
	Check("GetAsyncKeyState", Platform::Keyboard_GetAsyncKeyState(VK_SHIFT) == ::GetAsyncKeyState(VK_SHIFT));
	Check("GetSystemMetrics(SM_SWAPBUTTON)", Platform::Keyboard_GetSwapButtonMetric() == ::GetSystemMetrics(SM_SWAPBUTTON));
	BYTE saved[256];
	BYTE pressed[256];
	::GetKeyboardState(saved);
	std::memcpy(pressed, saved, sizeof(pressed));
	pressed[VK_F5] = 0x80;
	::SetKeyboardState(pressed);
	Check("GetKeyState: the thread's state", Platform::Keyboard_GetKeyState(VK_F5) < 0
		&& Platform::Keyboard_GetKeyState(VK_F5) == ::GetKeyState(VK_F5));
	::SetKeyboardState(saved);
	unsigned const scan = Platform::Keyboard_MapVirtualKey('A', 0);
	Check("MapVirtualKeyA", scan == ::MapVirtualKeyA('A', 0) && scan != 0);
	BYTE none[256] = {};
	WORD expected = 0;
	unsigned short got = 0;
	int const answer = Platform::Keyboard_ToAscii('A', scan, none, &got, 0);
	Check("ToAscii", answer == ::ToAscii('A', scan, none, &expected, 0) && answer == 1 && got == expected && got == 'a');
	char name[32] = {};
	char direct[32] = {};
	int const length = Platform::Keyboard_GetKeyNameText(static_cast<long>(scan) << 16, name, sizeof(name));
	Check("GetKeyNameTextA", length == ::GetKeyNameTextA(static_cast<LONG>(scan) << 16, direct, sizeof(direct))
		&& length > 0 && std::strcmp(name, direct) == 0);
}

void TestMouseAndTimer(HWND window)
{
	int const hidden = Platform::Mouse_ShowCursor(false);
	Check("ShowCursor: the system's count", ::ShowCursor(TRUE) == hidden + 1);
	::ShowCursor(FALSE);
	Check("ShowCursor: kept", Platform::Mouse_CursorDisplayCount == hidden);
	Check("ShowCursor: shown again", Platform::Mouse_ShowCursor(true) == hidden + 1);

	int const takes = Platform::Mouse_CaptureTakes;
	Check("SetCapture: none before", Platform::Mouse_SetCapture(window) == nullptr);
	Check("SetCapture: the window has it", ::GetCapture() == window && Platform::Mouse_GetCapture() == window
		&& Platform::Mouse_CaptureTakes == takes + 1);
	int const releases = Platform::Mouse_CaptureReleases;
	Platform::Mouse_ReleaseCapture();
	Check("ReleaseCapture: let go", ::GetCapture() == nullptr && Platform::Mouse_GetCapture() == nullptr
		&& Platform::Mouse_CaptureReleases == releases + 1);

	Platform::Timer_Set(window, 7, 10);
	Check("SetTimer: kept", Platform::Timer_Running && Platform::Timer_Window == window && Platform::Timer_ID == 7);
	MSG message{};
	bool ticked = false;
	for (int i = 0; i < 400 && !ticked; ++i) {
		ticked = ::PeekMessageA(&message, window, WM_TIMER, WM_TIMER, PM_REMOVE) && message.wParam == 7;
		if (!ticked) {
			::Sleep(5);
		}
	}
	Check("SetTimer: WM_TIMER came", ticked);
	Platform::Timer_Kill(window, 7);
	Check("KillTimer: gone", !Platform::Timer_Running && ::KillTimer(window, 7) == FALSE);

	POINT screen{};
	::GetCursorPos(&screen);
	Point2D point{};
	Check("GetCursorPos", Platform::Get_Cursor_Pos(&point) != 0 && point.X == screen.x && point.Y == screen.y);
	POINT client = screen;
	::ScreenToClient(window, &client);
	Point2D const inside = Platform::Cursor_ClientPosition(window);
	Check("GetCursorPos, ScreenToClient", inside.X == client.x && inside.Y == client.y);

	if (Platform::Register_Hot_Key(window, 1, MOD_ALT | MOD_CONTROL, 'Q') != 0) {
		Check("RegisterHotKey: taken", ::RegisterHotKey(window, 1, MOD_ALT | MOD_CONTROL, 'Q') == FALSE);
		::UnregisterHotKey(window, 1);
	} else {
		std::printf("UNTESTED RegisterHotKey: the display driver keeps no hot keys\n");
	}
}

void TestIme(HWND window)
{
	HIMC const context = ::ImmGetContext(window);
	void * const ours = reinterpret_cast<void *>(context);
	if (context == nullptr) {
		std::printf("UNTESTED the input method: no context\n");
	} else {
		Check("ImmGetCompositionStringA: no composition", Platform::Ime_Get_Composition_String(ours, GCS_COMPSTR, nullptr, 0)
			== ::ImmGetCompositionStringA(context, GCS_COMPSTR, nullptr, 0));
		Check("ImmNotifyIME", Platform::Ime_Notify(ours, NI_COMPOSITIONSTR, CPS_CANCEL, 0)
			== ::ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0));
		Check("ImmGetCandidateListA", Platform::Ime_Get_Candidate_List(ours, 0, nullptr, 0)
			== ::ImmGetCandidateListA(context, 0, nullptr, 0));
		BOOL const open = ::ImmGetOpenStatus(context);
		Check("ImmSetOpenStatus: opened", Platform::Ime_Set_Open_Status(ours, 1) != 0 && ::ImmGetOpenStatus(context));
		::ImmSetOpenStatus(context, open);
		void * const before = Platform::Ime_Associate_Context(window, nullptr);
		Check("ImmAssociateContext: the one before, none now", before == ours && ::ImmGetContext(window) == nullptr);
		::ImmAssociateContext(window, context);
		::ImmReleaseContext(window, context);
	}
	WideChar wide[8] = {};
	WCHAR direct[8] = {};
	Check("MultiByteToWideChar: with its terminator", Platform::Multi_Byte_To_Wide("abc", -1, wide, 8) == 4
		&& ::MultiByteToWideChar(CP_ACP, 0, "abc", -1, direct, 8) == 4 && std::memcmp(wide, direct, 8) == 0 && wide[2] == u'c');
	Check("MultiByteToWideChar: counted", Platform::Multi_Byte_To_Wide("abcd", 4, nullptr, 0) == 4);
	Check("MultiByteToWideChar: too small", Platform::Multi_Byte_To_Wide("abcd", 4, wide, 2) == 0);
}

void TestDrag(HWND window)
{
	HIMAGELIST const images = ::ImageList_Create(16, 16, ILC_COLOR32, 1, 1);
	HDC const screen = ::GetDC(nullptr);
	HBITMAP const bitmap = ::CreateCompatibleBitmap(screen, 16, 16);
	::ReleaseDC(nullptr, screen);
	::ImageList_Add(images, bitmap, nullptr);
	Check("ImageList_BeginDrag", Platform::Image_List_Begin_Drag(images, 0, 2, 3) != 0);
	POINT at{};
	POINT hot{};
	Check("ImageList_BeginDrag: a drag image", ::ImageList_GetDragImage(&at, &hot) != nullptr && hot.x == 2 && hot.y == 3);
	Check("ImageList_DragEnter", Platform::Image_List_Drag_Enter(window, 5, 6) != 0);
	Check("ImageList_DragMove", Platform::Image_List_Drag_Move(7, 8) != 0);
	::ImageList_GetDragImage(&at, &hot);
	Check("ImageList_DragMove: moved", at.x == 7 && at.y == 8);
	Check("ImageList_DragShowNolock", Platform::Image_List_Drag_Show_Nolock(0) != 0);
	Platform::Image_List_End_Drag();
	Check("ImageList_EndDrag: no drag image", ::ImageList_GetDragImage(&at, &hot) == nullptr);
	Check("ImageList_Destroy", Platform::Image_List_Destroy(images) != 0);
	::DeleteObject(bitmap);
	HWND const child = ::CreateWindowExA(0, "STATIC", "s", WS_CHILD | WS_VISIBLE, 10, 10, 20, 20, window, nullptr,
		::GetModuleHandleA(nullptr), nullptr);
	Check("ChildWindowFromPoint: the child", Platform::Child_Window_From_Point(window, Point2D{15, 15}) == child);
	Check("ChildWindowFromPoint: the parent", Platform::Child_Window_From_Point(window, Point2D{100, 100}) == window);
	Check("ChildWindowFromPoint: outside", Platform::Child_Window_From_Point(window, Point2D{-50, -50}) == nullptr);
}

void TestWindowsPaths()
{
	HANDLE const watchdog = ::CreateThread(nullptr, 0, &Watchdog, nullptr, 0, nullptr);
	HWND const window = ::CreateWindowExA(0, "STATIC", "W28B input", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200,
		nullptr, nullptr, ::GetModuleHandleA(nullptr), nullptr);
	Check("a window to work on", window != nullptr);
	TestKeyboard();
	TestMouseAndTimer(window);
	TestIme(window);
	TestDrag(window);
	::DestroyWindow(window);
	::TerminateThread(watchdog, 0);
	::CloseHandle(watchdog);
}

#else

void TestHostPaths()
{
	Check("host: no keys", Platform::Keyboard_GetAsyncKeyState(0x41) == 0 && Platform::Keyboard_GetKeyState(0x41) == 0
		&& Platform::Keyboard_GetAsyncKeyState(300) == 0 && Platform::Keyboard_GetSwapButtonMetric() == 0
		&& Platform::Keyboard_MapVirtualKey('A', 0) == 0);
	unsigned short got = 9;
	char name[4] = "x";
	Check("host: no layout", Platform::Keyboard_ToAscii('A', 0x1E, nullptr, &got, 0) == 0 && got == 9
		&& Platform::Keyboard_GetKeyNameText(0x1E0000, name, 4) == 0 && name[0] == 'x');
	Platform::Mouse_CursorDisplayCount = 0;
	Check("host: the count kept here", Platform::Mouse_ShowCursor(false) == -1 && Platform::Mouse_ShowCursor(true) == 0);
	int dummy = 0;
	Check("host: the capture kept here", Platform::Mouse_SetCapture(&dummy) == nullptr && Platform::Mouse_GetCapture() == &dummy);
	Platform::Mouse_ReleaseCapture();
	Check("host: released", Platform::Mouse_GetCapture() == nullptr);
	Platform::Timer_Set(&dummy, 7, 10);
	Check("host: the timer kept", Platform::Timer_Running && Platform::Timer_ID == 7 && Platform::Timer_Delay == 10);
	Platform::Timer_Kill(&dummy, 7);
	Check("host: the timer stopped", !Platform::Timer_Running);
	Point2D point{1, 1};
	Check("host: the cursor at the corner", Platform::Get_Cursor_Pos(&point) == 1 && point.X == 0
		&& Platform::Cursor_ClientPosition(&dummy).Y == 0);
	Check("host: no input method", Platform::Ime_Notify(nullptr, 0x15, 4, 0) == 0
		&& Platform::Ime_Get_Composition_String(nullptr, 8, nullptr, 0) == 0
		&& Platform::Ime_Associate_Context(nullptr, nullptr) == nullptr
		&& Platform::Ime_Get_Candidate_List(nullptr, 0, nullptr, 0) == 0 && Platform::Ime_Set_Open_Status(nullptr, 1) == 0);
	WideChar wide[8] = {};
	Check("host: widened byte for byte", Platform::Multi_Byte_To_Wide("abc", -1, wide, 8) == 4 && wide[2] == u'c'
		&& Platform::Multi_Byte_To_Wide("abcd", 4, wide, 2) == 0);
	Platform::Image_List_End_Drag();
	Check("host: no image lists", Platform::Image_List_Begin_Drag(nullptr, 0, 0, 0) == 0
		&& Platform::Image_List_Drag_Enter(nullptr, 0, 0) == 0 && Platform::Image_List_Drag_Show_Nolock(1) == 0
		&& Platform::Image_List_Drag_Move(1, 1) == 0 && Platform::Image_List_Destroy(nullptr) == 0
		&& Platform::Child_Window_From_Point(nullptr, point) == nullptr);
	Check("host: no hot key", Platform::Register_Hot_Key(nullptr, 1, 1, 'Q') == 0);
}

#endif

} // namespace

int main()
{
	TestHandlersAndStates();
#ifdef _WIN32
	TestWindowsPaths();
#else
	TestHostPaths();
#endif
	TestCursorCountByTest();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28b_input_test: all passed\n");
	return 0;
}
