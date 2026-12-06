#include "ui/dialogshims.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include "platform/windowprocedures.h"
#endif

#include <chrono>

namespace Platform {

unsigned (*TickCountHandler)() = nullptr;
int (*WindowEnabledHandler)(void * window) = nullptr;
int (*ValidateRectHandler)(void * window, void const * rect) = nullptr;
int (*ClassNameHandler)(void * window, char * buffer, int size) = nullptr;

unsigned Get_Tick_Count()
{
	if (TickCountHandler != nullptr) {
		return TickCountHandler();
	}
#ifdef _WIN32
	return ::GetTickCount(); // 0x7E1138
#else
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
#endif
}

int Is_Window_Enabled(void * window)
{
	if (WindowEnabledHandler != nullptr) {
		return WindowEnabledHandler(window);
	}
#ifdef _WIN32
	return ::IsWindowEnabled(static_cast<HWND>(window)); // 0x7E14E8
#else
	return 1;
#endif
}

int Validate_Rect(void * window, void const * rect)
{
	if (ValidateRectHandler != nullptr) {
		return ValidateRectHandler(window, rect);
	}
#ifdef _WIN32
	return ::ValidateRect(static_cast<HWND>(window), static_cast<RECT const *>(rect)); // 0x7E1478
#else
	return 1;
#endif
}

int Get_Class_Name(void * window, char * buffer, int size)
{
	if (ClassNameHandler != nullptr) {
		return ClassNameHandler(window, buffer, size);
	}
#ifdef _WIN32
	return ::GetClassNameA(static_cast<HWND>(window), buffer, size); // 0x7E14DC
#else
	if (buffer != nullptr && size > 0) {
		buffer[0] = '\0';
	}
	return 0;
#endif
}

unsigned short (*RegisterClassHandler)(WindowClass const * windowClass) = nullptr;
void * (*CreateWindowExHandler)(unsigned exStyle, char const * className, char const * windowName, unsigned style,
	int x, int y, int width, int height, void * parent, void * menu, void * instance, void * param) = nullptr;
void * (*CreateDialogParamHandler)(void * instance, char const * name, void * parent, DialogProc proc,
	std::intptr_t param) = nullptr;
void * (*ChildWindowFromPointHandler)(void * parent, Point2D point, unsigned flags) = nullptr;
void * (*StockObjectHandler)(int index) = nullptr;
std::intptr_t (*CallWindowProcHandler)(std::uintptr_t procedure, void * window, unsigned message,
	std::uintptr_t wParam, std::intptr_t lParam) = nullptr;

unsigned short Register_Class(WindowClass const * windowClass)
{
	if (RegisterClassHandler != nullptr) {
		return RegisterClassHandler(windowClass);
	}
#ifdef _WIN32
	WNDCLASSA native{};
	native.style = windowClass->Style;
	native.lpfnWndProc = reinterpret_cast<WNDPROC>(System_Procedure(windowClass->Procedure));
	native.cbClsExtra = windowClass->ClassExtra;
	native.cbWndExtra = windowClass->WindowExtra;
	native.hInstance = static_cast<HINSTANCE>(windowClass->Instance);
	native.hIcon = static_cast<HICON>(windowClass->Icon);
	native.hCursor = static_cast<HCURSOR>(windowClass->Cursor);
	native.hbrBackground = static_cast<HBRUSH>(windowClass->Background);
	native.lpszMenuName = windowClass->MenuName;
	native.lpszClassName = windowClass->ClassName;
	return ::RegisterClassA(&native); // 0x7E14D8
#else
	return 0;
#endif
}

void * Create_Window_Ex(unsigned exStyle, char const * className, char const * windowName, unsigned style, int x,
	int y, int width, int height, void * parent, void * menu, void * instance, void * param)
{
	if (CreateWindowExHandler == nullptr) {
#ifdef _WIN32
		return ::CreateWindowExA(exStyle, className, windowName, style, x, y, width, height, static_cast<HWND>(parent),
			static_cast<HMENU>(menu), static_cast<HINSTANCE>(instance), param); // 0x7E14D4
#else
		return nullptr;
#endif
	}
	return CreateWindowExHandler(exStyle, className, windowName, style, x, y, width, height, parent, menu, instance,
		param);
}

void * Create_Dialog_Param(void * instance, char const * name, void * parent, DialogProc proc, std::intptr_t param)
{
	if (CreateDialogParamHandler != nullptr) {
		return CreateDialogParamHandler(instance, name, parent, proc, param);
	}
#ifdef _WIN32
	return ::CreateDialogParamA(static_cast<HINSTANCE>(instance), name, static_cast<HWND>(parent),
		reinterpret_cast<DLGPROC>(System_Procedure(reinterpret_cast<std::uintptr_t>(proc))), param); // 0x7E1508
#else
	return nullptr;
#endif
}

void * Child_Window_From_Point(void * parent, Point2D point, unsigned flags)
{
	if (ChildWindowFromPointHandler != nullptr) {
		return ChildWindowFromPointHandler(parent, point, flags);
	}
#ifdef _WIN32
	return ::ChildWindowFromPointEx(static_cast<HWND>(parent), POINT{point.X, point.Y}, flags); // 0x7E13B8
#else
	return nullptr;
#endif
}

void * Get_Stock_Object(int index)
{
	if (StockObjectHandler != nullptr) {
		return StockObjectHandler(index);
	}
#ifdef _WIN32
	return ::GetStockObject(index); // 0x7E1094
#else
	return nullptr;
#endif
}

std::intptr_t Call_Window_Proc(std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	if (CallWindowProcHandler != nullptr) {
		return CallWindowProcHandler(procedure, window, message, wParam, lParam);
	}
#ifdef _WIN32
	return ::CallWindowProcA(reinterpret_cast<WNDPROC>(System_Procedure(procedure)), static_cast<HWND>(window), message, wParam,
		lParam); // 0x7E1488
#else
	return 0;
#endif
}

void * (*NextDialogTabItemHandler)(void * dialog, void * control, int previous) = nullptr;

void * Get_Next_Dialog_Tab_Item(void * dialog, void * control, int previous)
{
	if (NextDialogTabItemHandler != nullptr) {
		return NextDialogTabItemHandler(dialog, control, previous);
	}
#ifdef _WIN32
	return ::GetNextDlgTabItem(static_cast<HWND>(dialog), static_cast<HWND>(control), previous); // 0x7E14F0
#else
	return nullptr;
#endif
}

} // namespace Platform
