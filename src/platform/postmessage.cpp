#include "platform/postmessage.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*PostMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) = nullptr;

int Post_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (PostMessageHandler != nullptr) {
		return PostMessageHandler(window, message, wParam, lParam);
	}
#ifdef _WIN32
	return ::PostMessageA(static_cast<HWND>(window), message, wParam, lParam); // 0x7E14AC
#else
	return 0;
#endif
}

} // namespace Platform
