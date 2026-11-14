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

} // namespace Platform
