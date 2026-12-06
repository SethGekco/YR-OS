#include "platform/wintimer.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

bool Timer_Running = false;
void * Timer_Window = nullptr;
unsigned Timer_ID = 0;
unsigned Timer_Delay = 0;
int Timer_Sets = 0;
int Timer_Kills = 0;
Point2D Cursor_ScreenPosition{};

void Timer_Set(void * window, unsigned id, unsigned milliseconds)
{
#ifdef _WIN32
	::SetTimer(static_cast<HWND>(window), id, milliseconds, nullptr); // 0x7E1494
#endif
	Timer_Running = true;
	Timer_Window = window;
	Timer_ID = id;
	Timer_Delay = milliseconds;
	++Timer_Sets;
}

void Timer_Kill(void * window, unsigned id)
{
#ifdef _WIN32
	::KillTimer(static_cast<HWND>(window), id); // 0x7E148C
#endif
	if (Timer_Running && Timer_Window == window && Timer_ID == id) {
		Timer_Running = false;
	}
	++Timer_Kills;
}

#ifdef _WIN32
namespace {

// Modelling: a position a test set (not the corner) answers first, as a
// handler would; the game never sets one, so there the system answers.
bool Set_By_Test()
{
	return Cursor_ScreenPosition.X != 0 || Cursor_ScreenPosition.Y != 0;
}

} // namespace
#endif

Point2D Cursor_ClientPosition(void * window)
{
#ifdef _WIN32
	if (Set_By_Test()) {
		return Cursor_ScreenPosition;
	}
	POINT point{};
	::GetCursorPos(&point); // 0x7E13C0
	::ScreenToClient(static_cast<HWND>(window), &point); // 0x7E1458
	return Point2D{point.x, point.y};
#else
	(void)window;
	return Cursor_ScreenPosition;
#endif
}

int Get_Cursor_Pos(Point2D * point)
{
#ifdef _WIN32
	if (Set_By_Test()) {
		*point = Cursor_ScreenPosition;
		return 1;
	}
	static_assert(sizeof(Point2D) == sizeof(POINT), "a POINT");
	return ::GetCursorPos(reinterpret_cast<POINT *>(point)); // 0x7E13C0
#else
	*point = Cursor_ScreenPosition;
	return 1;
#endif
}

} // namespace Platform
