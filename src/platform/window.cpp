#include "platform/window.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void * (*SharedSectionMapper)(std::intptr_t handle) = nullptr;

void * Map_Shared_Section(std::intptr_t handle)
{
	if (SharedSectionMapper != nullptr) {
		return SharedSectionMapper(handle);
	}
#ifdef _WIN32
	return ::MapViewOfFileEx(reinterpret_cast<HANDLE>(handle), FILE_MAP_ALL_ACCESS, 0, 0, 0, nullptr);
#else
	return nullptr;
#endif
}

bool (*SharedSectionUnmapper)(void const * address) = nullptr;

bool Unmap_Shared_Section(void const * address)
{
	if (SharedSectionUnmapper != nullptr) {
		return SharedSectionUnmapper(address);
	}
#ifdef _WIN32
	return ::UnmapViewOfFile(address) != FALSE; // 0x7E1238
#else
	return false;
#endif
}

bool (*PeekMessageHandler)(Message * message, unsigned first, unsigned last, bool remove) = nullptr;

#ifdef _WIN32
namespace {

void From_System(MSG const & from, Message * message)
{
	message->Window = from.hwnd;
	message->Id = from.message;
	message->WParam = static_cast<std::uintptr_t>(from.wParam);
	message->LParam = static_cast<std::intptr_t>(from.lParam);
	message->Time = from.time;
	message->X = from.pt.x;
	message->Y = from.pt.y;
}

} // namespace
#endif

bool Peek_Message(Message * message, unsigned first, unsigned last, bool remove)
{
	if (PeekMessageHandler != nullptr) {
		return PeekMessageHandler(message, first, last, remove);
	}
#ifdef _WIN32
	MSG native{};
	if (!::PeekMessageA(&native, nullptr, first, last, remove ? PM_REMOVE : PM_NOREMOVE)) { // 0x7E1484
		return false;
	}
	From_System(native, message);
	return true;
#else
	return false;
#endif
}

int (*PeekWindowMessageHandler)(Message * message, void * window, unsigned first, unsigned last, unsigned remove) = nullptr;
bool CollapseHostKeyRepeat = true;
bool CorrectHostDroppedRect = true;
int HostDroppedRectShort = -1;

#ifdef _WIN32
namespace {

// Whether the host leaves the box out of CB_GETDROPPEDCONTROLRECT's answer
// (CorrectHostDroppedRect): a drop-down list combo box 200 rows high in a
// hidden window, asked once. Windows answers 200 rows; a host that leaves
// the box out answers 200 less the box's height (give or take a row).
bool Host_Drops_Short()
{
	if (HostDroppedRectShort < 0) {
		HostDroppedRectShort = 0;
		int const whole = 200;
		HINSTANCE const instance = ::GetModuleHandleA(nullptr);
		HWND const holder = ::CreateWindowExA(0, "Static", "", WS_POPUP, 0, 0, 100, whole, nullptr, nullptr, instance,
			nullptr);
		if (holder != nullptr) {
			HWND const probe = ::CreateWindowExA(0, "ComboBox", "", WS_CHILD | CBS_DROPDOWNLIST, 0, 0, 100, whole, holder,
				nullptr, instance, nullptr);
			if (probe != nullptr) {
				RECT dropped{};
				RECT box{};
				::SendMessageA(probe, CB_GETDROPPEDCONTROLRECT, 0, reinterpret_cast<LPARAM>(&dropped));
				::GetWindowRect(probe, &box);
				int const boxHeight = box.bottom - box.top;
				int const answered = dropped.bottom - dropped.top;
				int const missing = whole - answered - boxHeight;
				if (boxHeight > 0 && answered < whole && missing >= -2 && missing <= 2) {
					HostDroppedRectShort = 1;
				}
				::DestroyWindow(probe);
			}
			::DestroyWindow(holder);
		}
	}
	return HostDroppedRectShort == 1;
}

bool Is_Combo_Box(HWND window)
{
	char name[16];
	return ::GetClassNameA(window, name, sizeof name) > 0 && ::lstrcmpiA(name, "ComboBox") == 0;
}

} // namespace
#endif

namespace {

int Peek_Queue(Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	if (PeekWindowMessageHandler != nullptr) {
		return PeekWindowMessageHandler(message, window, first, last, remove);
	}
#ifdef _WIN32
	MSG native{};
	BOOL const got = ::PeekMessageA(&native, static_cast<HWND>(window), first, last, remove); // 0x7E1484
	if (got) {
		From_System(native, message);
	}
	return got;
#else
	return 0;
#endif
}

// The press a collapsed release stood before (CollapseHostKeyRepeat): its
// key and time, marked as a repeat when it is handed on.
bool RepeatPending = false;
std::uintptr_t RepeatKey = 0;
unsigned RepeatTime = 0;

} // namespace

int Peek_Window_Message(Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	for (;;) {
		int const got = Peek_Queue(message, window, first, last, remove);
		if (got == 0 || !CollapseHostKeyRepeat) {
			return got;
		}
		unsigned const id = message->Id;
		if (id == 0x100 || id == 0x104) { // WM_KEYDOWN, WM_SYSKEYDOWN
			if (RepeatPending && message->WParam == RepeatKey && message->Time == RepeatTime) {
				message->LParam |= 0x40000000; // the key was down before
				if ((remove & 1) != 0) {
					RepeatPending = false;
				}
			}
			return got;
		}
		if (id != 0x101 && id != 0x105) { // WM_KEYUP, WM_SYSKEYUP
			return got;
		}
		Message next;
		unsigned const press = id - 1;
		if (Peek_Queue(&next, message->Window, press, press, 0) == 0 || next.Id != press
			|| next.WParam != message->WParam || next.Time != message->Time) {
			return got;
		}
		// The host's repeat: the release goes, the press stays for the
		// next read.
		if ((remove & 1) == 0) {
			Message taken;
			Peek_Queue(&taken, message->Window, id, id, 1); // PM_REMOVE
		}
		RepeatPending = true;
		RepeatKey = message->WParam;
		RepeatTime = message->Time;
	}
}

void * (*CreateMutexHandler)(char const * name, unsigned * lastError) = nullptr;
void * (*OpenEventHandler)(char const * name) = nullptr;
bool (*SetEventHandler)(void * event) = nullptr;
void (*CloseHandleHandler)(void * handle) = nullptr;

void * Create_Mutex(char const * name, unsigned * lastError)
{
	if (CreateMutexHandler != nullptr) {
		return CreateMutexHandler(name, lastError);
	}
#ifdef _WIN32
	HANDLE const mutex = ::CreateMutexA(nullptr, FALSE, name); // 0x7E1248
	DWORD const error = ::GetLastError(); // 0x7E1200
	if (lastError != nullptr) {
		*lastError = error;
	}
	return mutex;
#else
	static char dummy;
	if (lastError != nullptr) {
		*lastError = 0;
	}
	return &dummy;
#endif
}

void * Open_Event(char const * name)
{
	if (OpenEventHandler != nullptr) {
		return OpenEventHandler(name);
	}
#ifdef _WIN32
	return ::OpenEventA(EVENT_MODIFY_STATE, TRUE, name); // 0x7E123C
#else
	return nullptr;
#endif
}

bool Set_Event(void * event)
{
	if (SetEventHandler != nullptr) {
		return SetEventHandler(event);
	}
#ifdef _WIN32
	return ::SetEvent(event) != FALSE; // 0x7E1234
#else
	return false;
#endif
}

void Close_Handle(void * handle)
{
	if (CloseHandleHandler != nullptr) {
		CloseHandleHandler(handle);
		return;
	}
#ifdef _WIN32
	::CloseHandle(handle); // 0x7E11E0
#endif
}

void * (*DialogItemHandler)(void * dialog, int id) = nullptr;
int (*ShowWindowHandler)(void * window, int command) = nullptr;
std::intptr_t (*SendMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) = nullptr;

void * Get_Dialog_Item(void * dialog, int id)
{
	if (DialogItemHandler != nullptr) {
		return DialogItemHandler(dialog, id);
	}
#ifdef _WIN32
	return ::GetDlgItem(static_cast<HWND>(dialog), id); // 0x7E14A8
#else
	return nullptr;
#endif
}

int Show_Window(void * window, int command)
{
	if (ShowWindowHandler != nullptr) {
		return ShowWindowHandler(window, command);
	}
#ifdef _WIN32
	return ::ShowWindow(static_cast<HWND>(window), command); // 0x7E1498
#else
	return 0;
#endif
}

std::intptr_t Send_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (SendMessageHandler != nullptr) {
		return SendMessageHandler(window, message, wParam, lParam);
	}
#ifdef _WIN32
	HWND const host = static_cast<HWND>(window);
	std::intptr_t const answer = ::SendMessageA(host, message, wParam, lParam); // 0x7E14A4
	if (message == CB_GETDROPPEDCONTROLRECT && lParam != 0 && CorrectHostDroppedRect && Is_Combo_Box(host)
		&& Host_Drops_Short()) {
		// The answer made Windows' (CorrectHostDroppedRect): down to the
		// list's bottom, below the box.
		RECT box{};
		if (::GetWindowRect(host, &box)) {
			reinterpret_cast<RECT *>(lParam)->bottom += box.bottom - box.top;
		}
	}
	return answer;
#else
	return 0;
#endif
}

std::intptr_t Send_Dialog_Item_Message(void * dialog, int id, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
#ifdef _WIN32
	// Without handlers the call itself; with either, the two steps it is
	// made of, so the handlers see them.
	// CB_GETDROPPEDCONTROLRECT goes through Send_Message for its answer
	// made Windows' (CorrectHostDroppedRect).
	if (DialogItemHandler == nullptr && SendMessageHandler == nullptr && message != CB_GETDROPPEDCONTROLRECT) {
		return ::SendDlgItemMessageA(static_cast<HWND>(dialog), id, message, wParam, lParam); // 0x7E1490
	}
#endif
	return Send_Message(Get_Dialog_Item(dialog, id), message, wParam, lParam);
}

int (*MessageBoxHandler)(void * window, char const * text, char const * caption, unsigned type) = nullptr;

int Message_Box(void * window, char const * text, char const * caption, unsigned type)
{
	if (MessageBoxHandler != nullptr) {
		return MessageBoxHandler(window, text, caption, type);
	}
#ifdef _WIN32
	return ::MessageBoxA(static_cast<HWND>(window), text, caption, type); // 0x7E1460
#else
	return 1;
#endif
}

int (*MessageBoxIndirectHandler)(MessageBoxParams const * params) = nullptr;

int Message_Box_Indirect(MessageBoxParams const * params)
{
	if (MessageBoxIndirectHandler != nullptr) {
		return MessageBoxIndirectHandler(params);
	}
#ifdef _WIN32
	MSGBOXPARAMSA native{};
	native.cbSize = params->Size;
	native.hwndOwner = static_cast<HWND>(params->Owner);
	native.hInstance = static_cast<HINSTANCE>(params->Instance);
	native.lpszText = params->Text;
	native.lpszCaption = params->Caption;
	native.dwStyle = params->Style;
	native.lpszIcon = params->Icon;
	native.dwContextHelpId = params->ContextHelpId;
	native.lpfnMsgBoxCallback = reinterpret_cast<MSGBOXCALLBACK>(params->Callback); // null in the executable
	native.dwLanguageId = params->LanguageId;
	return ::MessageBoxIndirectA(&native); // 0x7E1480
#else
	return 1;
#endif
}

void * (*OpenMutexHandler)(char const * name) = nullptr;
unsigned (*WaitForObjectHandler)(void * handle, unsigned milliseconds) = nullptr;
void * (*FindWindowHandler)(char const * className, char const * title) = nullptr;
int (*SetCurrentDirectoryHandler)(char const * path) = nullptr;

namespace {

Unhandled_Filter LastFilter = nullptr;

#ifdef _WIN32
// What the system calls for an exception nobody handled: the converted
// filter last set, with the EXCEPTION_POINTERS.
LONG WINAPI Filter_Trampoline(EXCEPTION_POINTERS * pointers)
{
	Unhandled_Filter const filter = LastFilter;
	return filter != nullptr ? filter(pointers) : EXCEPTION_CONTINUE_SEARCH;
}
#endif

} // namespace

void * Open_Mutex(char const * name)
{
	if (OpenMutexHandler != nullptr) {
		return OpenMutexHandler(name);
	}
#ifdef _WIN32
	return ::OpenMutexA(MUTEX_ALL_ACCESS, FALSE, name); // 0x7E114C
#else
	return nullptr;
#endif
}

unsigned Wait_For_Object(void * handle, unsigned milliseconds)
{
	if (WaitForObjectHandler != nullptr) {
		return WaitForObjectHandler(handle, milliseconds);
	}
#ifdef _WIN32
	return ::WaitForSingleObject(handle, milliseconds); // 0x7E11DC
#else
	return 0;
#endif
}

void * Find_Window(char const * className, char const * title)
{
	if (FindWindowHandler != nullptr) {
		return FindWindowHandler(className, title);
	}
#ifdef _WIN32
	return ::FindWindowA(className, title); // 0x7E1448
#else
	return nullptr;
#endif
}

int Set_Current_Directory(char const * path)
{
	if (SetCurrentDirectoryHandler != nullptr) {
		return SetCurrentDirectoryHandler(path);
	}
#ifdef _WIN32
	return ::SetCurrentDirectoryA(path); // 0x7E1148
#else
	return 1;
#endif
}

void Set_Unhandled_Exception_Filter(Unhandled_Filter filter)
{
	LastFilter = filter;
#ifdef _WIN32
	::SetUnhandledExceptionFilter(filter != nullptr ? &Filter_Trampoline : nullptr); // 0x7E1144
#endif
}

Unhandled_Filter Exception_Filter()
{
	return LastFilter;
}

} // namespace Platform
