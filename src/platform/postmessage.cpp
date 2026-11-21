#include "platform/postmessage.h"

namespace Platform {

int (*PostMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) = nullptr;

int Post_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return PostMessageHandler != nullptr ? PostMessageHandler(window, message, wParam, lParam) : 0;
}

} // namespace Platform
