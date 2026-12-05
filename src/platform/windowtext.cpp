#include "platform/windowtext.h"

namespace Platform {

int (*WindowTextHandler)(void * window, char * buffer, int size) = nullptr;

int Get_Window_Text(void * window, char * buffer, int size)
{
	return WindowTextHandler != nullptr ? WindowTextHandler(window, buffer, size) : 0;
}

} // namespace Platform
