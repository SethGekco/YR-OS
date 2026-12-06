#include "platform/redrawwindow.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*RedrawWindowHandler)(void * window, void const * rect, void * region, unsigned flags) = nullptr;

int Redraw_Window(void * window, void const * rect, void * region, unsigned flags)
{
	if (RedrawWindowHandler != nullptr) {
		return RedrawWindowHandler(window, rect, region, flags);
	}
#ifdef _WIN32
	return ::RedrawWindow(static_cast<HWND>(window), static_cast<RECT const *>(rect), static_cast<HRGN>(region), flags); // 0x7E142C
#else
	return 0;
#endif
}

} // namespace Platform
