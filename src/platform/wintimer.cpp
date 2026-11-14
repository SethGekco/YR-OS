#include "platform/wintimer.h"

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
	Timer_Running = true;
	Timer_Window = window;
	Timer_ID = id;
	Timer_Delay = milliseconds;
	++Timer_Sets;
}

void Timer_Kill(void * window, unsigned id)
{
	if (Timer_Running && Timer_Window == window && Timer_ID == id) {
		Timer_Running = false;
	}
	++Timer_Kills;
}

Point2D Cursor_ClientPosition(void * window)
{
	(void)window;
	return Cursor_ScreenPosition;
}

int Get_Cursor_Pos(Point2D * point)
{
	*point = Cursor_ScreenPosition;
	return 1;
}

} // namespace Platform
