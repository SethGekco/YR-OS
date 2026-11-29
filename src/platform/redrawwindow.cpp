#include "platform/redrawwindow.h"

namespace Platform {

int (*RedrawWindowHandler)(void * window, void const * rect, void * region, unsigned flags) = nullptr;

int Redraw_Window(void * window, void const * rect, void * region, unsigned flags)
{
	return RedrawWindowHandler != nullptr ? RedrawWindowHandler(window, rect, region, flags) : 0;
}

} // namespace Platform
