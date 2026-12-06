#include "platform/windowops.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include "platform/windowprocedures.h"
#endif

namespace Platform {

#ifdef _WIN32
namespace {

// LTRBStruct is a RECT and Point2D a POINT, field for field.
static_assert(sizeof(LTRBStruct) == sizeof(RECT) && sizeof(Point2D) == sizeof(POINT), "RECT and POINT layouts");

RECT * Native(LTRBStruct * rect)
{
	return reinterpret_cast<RECT *>(rect);
}

POINT * Native(Point2D * point)
{
	return reinterpret_cast<POINT *>(point);
}

// EnumChildWindows' __stdcall callback hands each child on to the
// converted callback with the caller's parameter.
struct Enumeration
{
	EnumChildProc Proc;
	std::intptr_t Param;
};

BOOL CALLBACK Enumeration_Trampoline(HWND window, LPARAM lParam)
{
	Enumeration const * const enumeration = reinterpret_cast<Enumeration const *>(lParam);
	return enumeration->Proc(window, enumeration->Param);
}

} // namespace
#endif

int (*InvalidateRectHandler)(void * window, void const * rect, int erase) = nullptr;
unsigned (*DriveTypeHandler)(char const * root) = nullptr;
int (*SystemMetricsHandler)(int index) = nullptr;
int (*ClientRectHandler)(void * window, LTRBStruct * rect) = nullptr;
int (*ClientToScreenHandler)(void * window, Point2D * point) = nullptr;
int (*WindowPosHandler)(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags) = nullptr;

int Invalidate_Rect(void * window, void const * rect, int erase)
{
	if (InvalidateRectHandler != nullptr) {
		return InvalidateRectHandler(window, rect, erase);
	}
#ifdef _WIN32
	return ::InvalidateRect(static_cast<HWND>(window), static_cast<RECT const *>(rect), erase); // 0x7E149C
#else
	return 0;
#endif
}

unsigned Get_Drive_Type(char const * root)
{
	if (DriveTypeHandler != nullptr) {
		return DriveTypeHandler(root);
	}
#ifdef _WIN32
	return ::GetDriveTypeA(root); // 0x7E125C
#else
	return 1;
#endif
}

int Get_System_Metrics(int index)
{
	if (SystemMetricsHandler != nullptr) {
		return SystemMetricsHandler(index);
	}
#ifdef _WIN32
	return ::GetSystemMetrics(index); // 0x7E13EC
#else
	return 0;
#endif
}

int Get_Client_Rect(void * window, LTRBStruct * rect)
{
	if (ClientRectHandler != nullptr) {
		return ClientRectHandler(window, rect);
	}
#ifdef _WIN32
	return ::GetClientRect(static_cast<HWND>(window), Native(rect)); // 0x7E14C4
#else
	return 0;
#endif
}

int Client_To_Screen(void * window, Point2D * point)
{
	if (ClientToScreenHandler != nullptr) {
		return ClientToScreenHandler(window, point);
	}
#ifdef _WIN32
	return ::ClientToScreen(static_cast<HWND>(window), Native(point)); // 0x7E14B8
#else
	return 0;
#endif
}

int Set_Window_Pos(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags)
{
	if (WindowPosHandler != nullptr) {
		return WindowPosHandler(window, insertAfter, x, y, width, height, flags);
	}
#ifdef _WIN32
	return ::SetWindowPos(static_cast<HWND>(window), static_cast<HWND>(insertAfter), x, y, width, height, flags); // 0x7E13F0
#else
	return 0;
#endif
}

int (*UpdateWindowHandler)(void * window) = nullptr;
int (*ForegroundWindowHandler)(void * window) = nullptr;
void * (*ActiveWindowHandler)() = nullptr;
void * (*SetActiveWindowHandler)(void * window) = nullptr;
std::intptr_t (*WindowLongHandler)(void * window, int index) = nullptr;
int (*WindowRectHandler)(void * window, LTRBStruct * rect) = nullptr;
void * (*FindResourceHandler)(void * module, char const * name, char const * type) = nullptr;
void * (*LoadResourceHandler)(void * module, void * resource) = nullptr;
void * (*LockResourceHandler)(void * loaded) = nullptr;

int Update_Window(void * window)
{
	if (UpdateWindowHandler != nullptr) {
		return UpdateWindowHandler(window);
	}
#ifdef _WIN32
	return ::UpdateWindow(static_cast<HWND>(window)); // 0x7E146C
#else
	return 0;
#endif
}

int Set_Foreground_Window(void * window)
{
	if (ForegroundWindowHandler != nullptr) {
		return ForegroundWindowHandler(window);
	}
#ifdef _WIN32
	return ::SetForegroundWindow(static_cast<HWND>(window)); // 0x7E14D0
#else
	return 0;
#endif
}

void * Get_Active_Window()
{
	if (ActiveWindowHandler != nullptr) {
		return ActiveWindowHandler();
	}
#ifdef _WIN32
	return ::GetActiveWindow(); // 0x7E13AC
#else
	return nullptr;
#endif
}

void * Set_Active_Window(void * window)
{
	if (SetActiveWindowHandler != nullptr) {
		return SetActiveWindowHandler(window);
	}
#ifdef _WIN32
	return ::SetActiveWindow(static_cast<HWND>(window)); // 0x7E1428
#else
	return nullptr;
#endif
}

std::intptr_t Get_Window_Long(void * window, int index)
{
	if (WindowLongHandler != nullptr) {
		return WindowLongHandler(window, index);
	}
#ifdef _WIN32
	LONG const value = ::GetWindowLongA(static_cast<HWND>(window), index); // 0x7E1474
	// A procedure answers by the game's name for it.
	return index == GWL_WNDPROC ? static_cast<std::intptr_t>(Game_Procedure(static_cast<std::uintptr_t>(value))) : value;
#else
	return 0;
#endif
}

int Get_Window_Rect(void * window, LTRBStruct * rect)
{
	if (WindowRectHandler != nullptr) {
		return WindowRectHandler(window, rect);
	}
#ifdef _WIN32
	return ::GetWindowRect(static_cast<HWND>(window), Native(rect)); // 0x7E13BC
#else
	return 0;
#endif
}

void * Find_Resource(void * module, char const * name, char const * type)
{
	if (FindResourceHandler != nullptr) {
		return FindResourceHandler(module, name, type);
	}
#ifdef _WIN32
	return ::FindResourceA(static_cast<HMODULE>(module), name, type); // 0x7E122C
#else
	return nullptr;
#endif
}

void * Load_Resource(void * module, void * resource)
{
	if (LoadResourceHandler != nullptr) {
		return LoadResourceHandler(module, resource);
	}
#ifdef _WIN32
	return ::LoadResource(static_cast<HMODULE>(module), static_cast<HRSRC>(resource)); // 0x7E1230
#else
	return nullptr;
#endif
}

void * Lock_Resource(void * loaded)
{
	if (LockResourceHandler != nullptr) {
		return LockResourceHandler(loaded);
	}
#ifdef _WIN32
	return ::LockResource(static_cast<HGLOBAL>(loaded)); // 0x7E1228
#else
	return nullptr;
#endif
}

void * (*MenuHandler)(void * window) = nullptr;
int (*AdjustWindowRectHandler)(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle) = nullptr;
int (*MoveWindowHandler)(void * window, int x, int y, int width, int height, int repaint) = nullptr;

void * Get_Menu(void * window)
{
	if (MenuHandler != nullptr) {
		return MenuHandler(window);
	}
#ifdef _WIN32
	return ::GetMenu(static_cast<HWND>(window)); // 0x7E1404
#else
	return nullptr;
#endif
}

int Adjust_Window_Rect_Ex(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle)
{
	if (AdjustWindowRectHandler != nullptr) {
		return AdjustWindowRectHandler(rect, style, menu, exStyle);
	}
#ifdef _WIN32
	return ::AdjustWindowRectEx(Native(rect), style, menu, exStyle); // 0x7E1400
#else
	return 0;
#endif
}

int Move_Window(void * window, int x, int y, int width, int height, int repaint)
{
	if (MoveWindowHandler != nullptr) {
		return MoveWindowHandler(window, x, y, width, height, repaint);
	}
#ifdef _WIN32
	return ::MoveWindow(static_cast<HWND>(window), x, y, width, height, repaint); // 0x7E1398
#else
	return 0;
#endif
}

int (*EnumChildWindowsHandler)(void * parent, EnumChildProc proc, std::intptr_t param) = nullptr;

int Enum_Child_Windows(void * parent, EnumChildProc proc, std::intptr_t param)
{
	if (EnumChildWindowsHandler != nullptr) {
		return EnumChildWindowsHandler(parent, proc, param);
	}
#ifdef _WIN32
	Enumeration enumeration{proc, param};
	return ::EnumChildWindows(static_cast<HWND>(parent), &Enumeration_Trampoline,
		reinterpret_cast<LPARAM>(&enumeration)); // 0x7E14E4
#else
	return 0;
#endif
}

void * (*CreateDialogIndirectHandler)(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param) = nullptr;
int (*DestroyWindowHandler)(void * window) = nullptr;
void * (*FocusHandler)(void * window) = nullptr;
std::intptr_t (*SetWindowLongHandler)(void * window, int index, std::intptr_t value) = nullptr;
int (*EnableWindowHandler)(void * window, int enable) = nullptr;

void * Create_Dialog_Indirect(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param)
{
	if (CreateDialogIndirectHandler != nullptr) {
		return CreateDialogIndirectHandler(instance, dialogTemplate, parent, proc, param);
	}
#ifdef _WIN32
	return ::CreateDialogIndirectParamA(static_cast<HINSTANCE>(instance), static_cast<LPCDLGTEMPLATEA>(dialogTemplate),
		static_cast<HWND>(parent), reinterpret_cast<DLGPROC>(System_Procedure(reinterpret_cast<std::uintptr_t>(proc))),
		param); // 0x7E1450
#else
	return nullptr;
#endif
}

int Destroy_Window(void * window)
{
	if (DestroyWindowHandler != nullptr) {
		return DestroyWindowHandler(window);
	}
#ifdef _WIN32
	return ::DestroyWindow(static_cast<HWND>(window)); // 0x7E13F4
#else
	return 0;
#endif
}

void * Set_Focus(void * window)
{
	if (FocusHandler != nullptr) {
		return FocusHandler(window);
	}
#ifdef _WIN32
	return ::SetFocus(static_cast<HWND>(window)); // 0x7E13CC
#else
	return nullptr;
#endif
}

std::intptr_t Set_Window_Long(void * window, int index, std::intptr_t value)
{
	if (SetWindowLongHandler != nullptr) {
		return SetWindowLongHandler(window, index, value);
	}
#ifdef _WIN32
	if (index == GWL_WNDPROC) {
		// A procedure goes in through its trampoline; the one before
		// answers by the game's name for it.
		LONG const old = ::SetWindowLongA(static_cast<HWND>(window), index,
			static_cast<LONG>(System_Procedure(static_cast<std::uintptr_t>(value)))); // 0x7E1470
		return static_cast<std::intptr_t>(Game_Procedure(static_cast<std::uintptr_t>(old)));
	}
	return ::SetWindowLongA(static_cast<HWND>(window), index, static_cast<LONG>(value)); // 0x7E1470
#else
	return 0;
#endif
}

int Enable_Window(void * window, int enable)
{
	if (EnableWindowHandler != nullptr) {
		return EnableWindowHandler(window, enable);
	}
#ifdef _WIN32
	return ::EnableWindow(static_cast<HWND>(window), enable); // 0x7E14A0
#else
	return 0;
#endif
}

int (*WinHelpHandler)(void * window, char const * file, unsigned command, std::uintptr_t data) = nullptr;
unsigned (*ContextHelpIdHandler)(void * window) = nullptr;

int Win_Help(void * window, char const * file, unsigned command, std::uintptr_t data)
{
	if (WinHelpHandler != nullptr) {
		return WinHelpHandler(window, file, command, data);
	}
#ifdef _WIN32
	return ::WinHelpA(static_cast<HWND>(window), file, command, data); // 0x7E1434
#else
	return 0;
#endif
}

unsigned Get_Window_Context_Help_Id(void * window)
{
	if (ContextHelpIdHandler != nullptr) {
		return ContextHelpIdHandler(window);
	}
#ifdef _WIN32
	return ::GetWindowContextHelpId(static_cast<HWND>(window)); // 0x7E1430
#else
	return 0;
#endif
}

} // namespace Platform
