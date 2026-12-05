// Platform shims of the owner-draw window procedures (ui/ownerdrawshims.h).

#include "ui/ownerdrawshims.h"

namespace Platform {

int (*UpdateRectHandler)(void * window, LTRBStruct * rect, int erase) = nullptr;
void * (*GetWindowHandler)(void * window, unsigned command) = nullptr;
void * (*GetFocusHandler)() = nullptr;
int (*LockWindowUpdateHandler)(void * window) = nullptr;
int (*BringWindowToTopHandler)(void * window) = nullptr;
unsigned (*BkColorHandler)(void * dc) = nullptr;
int (*BkModeHandler)(void * dc) = nullptr;
unsigned (*TextColorHandler)(void * dc) = nullptr;
void * (*WindowFromPointHandler)(Point2D point) = nullptr;
int (*ScreenToClientHandler)(void * window, Point2D * point) = nullptr;

int Get_Update_Rect(void * window, LTRBStruct * rect, int erase)
{
	if (UpdateRectHandler != nullptr) {
		return UpdateRectHandler(window, rect, erase);
	}
	if (rect != nullptr) {
		*rect = LTRBStruct{};
	}
	return 0;
}

void * Get_Window(void * window, unsigned command)
{
	return GetWindowHandler != nullptr ? GetWindowHandler(window, command) : nullptr;
}

void * Get_Focus()
{
	return GetFocusHandler != nullptr ? GetFocusHandler() : nullptr;
}

int Lock_Window_Update(void * window)
{
	return LockWindowUpdateHandler != nullptr ? LockWindowUpdateHandler(window) : 1;
}

int Bring_Window_To_Top(void * window)
{
	return BringWindowToTopHandler != nullptr ? BringWindowToTopHandler(window) : 1;
}

unsigned Get_Bk_Color(void * dc)
{
	return BkColorHandler != nullptr ? BkColorHandler(dc) : 0xFFFFFFu;
}

int Get_Bk_Mode(void * dc)
{
	return BkModeHandler != nullptr ? BkModeHandler(dc) : 2;
}

unsigned Get_Text_Color(void * dc)
{
	return TextColorHandler != nullptr ? TextColorHandler(dc) : 0u;
}

int Intersect_Rect(LTRBStruct * out, LTRBStruct const * a, LTRBStruct const * b)
{
	LTRBStruct overlap{
		a->Left > b->Left ? a->Left : b->Left,
		a->Top > b->Top ? a->Top : b->Top,
		a->Right < b->Right ? a->Right : b->Right,
		a->Bottom < b->Bottom ? a->Bottom : b->Bottom,
	};
	if (overlap.Left >= overlap.Right || overlap.Top >= overlap.Bottom) {
		*out = LTRBStruct{};
		return 0;
	}
	*out = overlap;
	return 1;
}

void * Window_From_Point(Point2D point)
{
	return WindowFromPointHandler != nullptr ? WindowFromPointHandler(point) : nullptr;
}

int Screen_To_Client(void * window, Point2D * point)
{
	return ScreenToClientHandler != nullptr ? ScreenToClientHandler(window, point) : 1;
}

} // namespace Platform

namespace Platform {

void * (*CreateSolidBrushHandler)(unsigned color) = nullptr;

void * Create_Solid_Brush(unsigned color)
{
	return CreateSolidBrushHandler != nullptr ? CreateSolidBrushHandler(color) : nullptr;
}

} // namespace Platform
