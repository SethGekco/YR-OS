#include "platform/windowtext.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*WindowTextHandler)(void * window, char * buffer, int size) = nullptr;

int Get_Window_Text(void * window, char * buffer, int size)
{
	if (WindowTextHandler != nullptr) {
		return WindowTextHandler(window, buffer, size);
	}
#ifdef _WIN32
	return ::GetWindowTextA(static_cast<HWND>(window), buffer, size); // 0x7E150C
#else
	return 0;
#endif
}

} // namespace Platform
