#include "platform/windowops.h"

namespace Platform {

int (*InvalidateRectHandler)(void * window, void const * rect, int erase) = nullptr;
unsigned (*DriveTypeHandler)(char const * root) = nullptr;
int (*SystemMetricsHandler)(int index) = nullptr;
int (*ClientRectHandler)(void * window, LTRBStruct * rect) = nullptr;
int (*ClientToScreenHandler)(void * window, Point2D * point) = nullptr;
int (*WindowPosHandler)(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags) = nullptr;

int Invalidate_Rect(void * window, void const * rect, int erase)
{
	return InvalidateRectHandler != nullptr ? InvalidateRectHandler(window, rect, erase) : 0;
}

unsigned Get_Drive_Type(char const * root)
{
	return DriveTypeHandler != nullptr ? DriveTypeHandler(root) : 1;
}

int Get_System_Metrics(int index)
{
	return SystemMetricsHandler != nullptr ? SystemMetricsHandler(index) : 0;
}

int Get_Client_Rect(void * window, LTRBStruct * rect)
{
	return ClientRectHandler != nullptr ? ClientRectHandler(window, rect) : 0;
}

int Client_To_Screen(void * window, Point2D * point)
{
	return ClientToScreenHandler != nullptr ? ClientToScreenHandler(window, point) : 0;
}

int Set_Window_Pos(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags)
{
	return WindowPosHandler != nullptr ? WindowPosHandler(window, insertAfter, x, y, width, height, flags) : 0;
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
	return UpdateWindowHandler != nullptr ? UpdateWindowHandler(window) : 0;
}

int Set_Foreground_Window(void * window)
{
	return ForegroundWindowHandler != nullptr ? ForegroundWindowHandler(window) : 0;
}

void * Get_Active_Window()
{
	return ActiveWindowHandler != nullptr ? ActiveWindowHandler() : nullptr;
}

void * Set_Active_Window(void * window)
{
	return SetActiveWindowHandler != nullptr ? SetActiveWindowHandler(window) : nullptr;
}

std::intptr_t Get_Window_Long(void * window, int index)
{
	return WindowLongHandler != nullptr ? WindowLongHandler(window, index) : 0;
}

int Get_Window_Rect(void * window, LTRBStruct * rect)
{
	return WindowRectHandler != nullptr ? WindowRectHandler(window, rect) : 0;
}

void * Find_Resource(void * module, char const * name, char const * type)
{
	return FindResourceHandler != nullptr ? FindResourceHandler(module, name, type) : nullptr;
}

void * Load_Resource(void * module, void * resource)
{
	return LoadResourceHandler != nullptr ? LoadResourceHandler(module, resource) : nullptr;
}

void * Lock_Resource(void * loaded)
{
	return LockResourceHandler != nullptr ? LockResourceHandler(loaded) : nullptr;
}

void * (*MenuHandler)(void * window) = nullptr;
int (*AdjustWindowRectHandler)(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle) = nullptr;
int (*MoveWindowHandler)(void * window, int x, int y, int width, int height, int repaint) = nullptr;

void * Get_Menu(void * window)
{
	return MenuHandler != nullptr ? MenuHandler(window) : nullptr;
}

int Adjust_Window_Rect_Ex(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle)
{
	return AdjustWindowRectHandler != nullptr ? AdjustWindowRectHandler(rect, style, menu, exStyle) : 0;
}

int Move_Window(void * window, int x, int y, int width, int height, int repaint)
{
	return MoveWindowHandler != nullptr ? MoveWindowHandler(window, x, y, width, height, repaint) : 0;
}

int (*EnumChildWindowsHandler)(void * parent, EnumChildProc proc, std::intptr_t param) = nullptr;

int Enum_Child_Windows(void * parent, EnumChildProc proc, std::intptr_t param)
{
	return EnumChildWindowsHandler != nullptr ? EnumChildWindowsHandler(parent, proc, param) : 0;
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
	return CreateDialogIndirectHandler != nullptr ? CreateDialogIndirectHandler(instance, dialogTemplate, parent, proc, param)
		: nullptr;
}

int Destroy_Window(void * window)
{
	return DestroyWindowHandler != nullptr ? DestroyWindowHandler(window) : 0;
}

void * Set_Focus(void * window)
{
	return FocusHandler != nullptr ? FocusHandler(window) : nullptr;
}

std::intptr_t Set_Window_Long(void * window, int index, std::intptr_t value)
{
	return SetWindowLongHandler != nullptr ? SetWindowLongHandler(window, index, value) : 0;
}

int Enable_Window(void * window, int enable)
{
	return EnableWindowHandler != nullptr ? EnableWindowHandler(window, enable) : 0;
}

int (*WinHelpHandler)(void * window, char const * file, unsigned command, std::uintptr_t data) = nullptr;
unsigned (*ContextHelpIdHandler)(void * window) = nullptr;

int Win_Help(void * window, char const * file, unsigned command, std::uintptr_t data)
{
	return WinHelpHandler != nullptr ? WinHelpHandler(window, file, command, data) : 0;
}

unsigned Get_Window_Context_Help_Id(void * window)
{
	return ContextHelpIdHandler != nullptr ? ContextHelpIdHandler(window) : 0;
}

} // namespace Platform
