#include "ui/dialogshims.h"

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
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
}

int Is_Window_Enabled(void * window)
{
	return WindowEnabledHandler != nullptr ? WindowEnabledHandler(window) : 1;
}

int Validate_Rect(void * window, void const * rect)
{
	return ValidateRectHandler != nullptr ? ValidateRectHandler(window, rect) : 1;
}

int Get_Class_Name(void * window, char * buffer, int size)
{
	if (ClassNameHandler != nullptr) {
		return ClassNameHandler(window, buffer, size);
	}
	if (buffer != nullptr && size > 0) {
		buffer[0] = '\0';
	}
	return 0;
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
	return RegisterClassHandler != nullptr ? RegisterClassHandler(windowClass) : 0;
}

void * Create_Window_Ex(unsigned exStyle, char const * className, char const * windowName, unsigned style, int x,
	int y, int width, int height, void * parent, void * menu, void * instance, void * param)
{
	if (CreateWindowExHandler == nullptr) {
		return nullptr;
	}
	return CreateWindowExHandler(exStyle, className, windowName, style, x, y, width, height, parent, menu, instance,
		param);
}

void * Create_Dialog_Param(void * instance, char const * name, void * parent, DialogProc proc, std::intptr_t param)
{
	return CreateDialogParamHandler != nullptr ? CreateDialogParamHandler(instance, name, parent, proc, param)
	                                           : nullptr;
}

void * Child_Window_From_Point(void * parent, Point2D point, unsigned flags)
{
	return ChildWindowFromPointHandler != nullptr ? ChildWindowFromPointHandler(parent, point, flags) : nullptr;
}

void * Get_Stock_Object(int index)
{
	return StockObjectHandler != nullptr ? StockObjectHandler(index) : nullptr;
}

std::intptr_t Call_Window_Proc(std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return CallWindowProcHandler != nullptr ? CallWindowProcHandler(procedure, window, message, wParam, lParam) : 0;
}

void * (*NextDialogTabItemHandler)(void * dialog, void * control, int previous) = nullptr;

void * Get_Next_Dialog_Tab_Item(void * dialog, void * control, int previous)
{
	return NextDialogTabItemHandler != nullptr ? NextDialogTabItemHandler(dialog, control, previous) : nullptr;
}

} // namespace Platform
