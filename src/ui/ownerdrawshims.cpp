// Platform shims of the owner-draw window procedures (ui/ownerdrawshims.h).

#include "ui/ownerdrawshims.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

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
#ifdef _WIN32
	return ::GetUpdateRect(static_cast<HWND>(window), reinterpret_cast<RECT *>(rect), erase); // 0x7E139C
#else
	if (rect != nullptr) {
		*rect = LTRBStruct{};
	}
	return 0;
#endif
}

void * Get_Window(void * window, unsigned command)
{
	if (GetWindowHandler != nullptr) {
		return GetWindowHandler(window, command);
	}
#ifdef _WIN32
	return ::GetWindow(static_cast<HWND>(window), command); // 0x7E14C8
#else
	return nullptr;
#endif
}

void * Get_Focus()
{
	if (GetFocusHandler != nullptr) {
		return GetFocusHandler();
	}
#ifdef _WIN32
	return ::GetFocus(); // 0x7E13A0
#else
	return nullptr;
#endif
}

int Lock_Window_Update(void * window)
{
	if (LockWindowUpdateHandler != nullptr) {
		return LockWindowUpdateHandler(window);
	}
#ifdef _WIN32
	return ::LockWindowUpdate(static_cast<HWND>(window)); // 0x7E145C
#else
	return 1;
#endif
}

int Bring_Window_To_Top(void * window)
{
	if (BringWindowToTopHandler != nullptr) {
		return BringWindowToTopHandler(window);
	}
#ifdef _WIN32
	return ::BringWindowToTop(static_cast<HWND>(window)); // 0x7E14CC
#else
	return 1;
#endif
}

unsigned Get_Bk_Color(void * dc)
{
	if (BkColorHandler != nullptr) {
		return BkColorHandler(dc);
	}
#ifdef _WIN32
	return ::GetBkColor(static_cast<HDC>(dc)); // 0x7E1080
#else
	return 0xFFFFFFu;
#endif
}

int Get_Bk_Mode(void * dc)
{
	if (BkModeHandler != nullptr) {
		return BkModeHandler(dc);
	}
#ifdef _WIN32
	return ::GetBkMode(static_cast<HDC>(dc)); // 0x7E1084
#else
	return 2;
#endif
}

unsigned Get_Text_Color(void * dc)
{
	if (TextColorHandler != nullptr) {
		return TextColorHandler(dc);
	}
#ifdef _WIN32
	return ::GetTextColor(static_cast<HDC>(dc)); // 0x7E1088
#else
	return 0u;
#endif
}

int Intersect_Rect(LTRBStruct * out, LTRBStruct const * a, LTRBStruct const * b)
{
#ifdef _WIN32
	return ::IntersectRect(reinterpret_cast<RECT *>(out), reinterpret_cast<RECT const *>(a),
		reinterpret_cast<RECT const *>(b)); // 0x7E147C
#else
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
#endif
}

void * Window_From_Point(Point2D point)
{
	if (WindowFromPointHandler != nullptr) {
		return WindowFromPointHandler(point);
	}
#ifdef _WIN32
	return ::WindowFromPoint(POINT{point.X, point.Y}); // 0x7E1468
#else
	return nullptr;
#endif
}

int Screen_To_Client(void * window, Point2D * point)
{
	if (ScreenToClientHandler != nullptr) {
		return ScreenToClientHandler(window, point);
	}
#ifdef _WIN32
	return ::ScreenToClient(static_cast<HWND>(window), reinterpret_cast<POINT *>(point)); // 0x7E1458
#else
	return 1;
#endif
}

} // namespace Platform

namespace Platform {

void * (*CreateSolidBrushHandler)(unsigned color) = nullptr;

void * Create_Solid_Brush(unsigned color)
{
	if (CreateSolidBrushHandler != nullptr) {
		return CreateSolidBrushHandler(color);
	}
#ifdef _WIN32
	return ::CreateSolidBrush(color); // 0x7E1078
#else
	return nullptr;
#endif
}

} // namespace Platform
