#include "platform/windowtree.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void * (*ParentHandler)(void * window) = nullptr;
int (*WindowVisibleHandler)(void * window) = nullptr;

void * Get_Parent(void * window)
{
	if (ParentHandler != nullptr) {
		return ParentHandler(window);
	}
#ifdef _WIN32
	return ::GetParent(static_cast<HWND>(window)); // 0x7E14EC
#else
	return nullptr;
#endif
}

int Is_Window_Visible(void * window)
{
	if (WindowVisibleHandler != nullptr) {
		return WindowVisibleHandler(window);
	}
#ifdef _WIN32
	return ::IsWindowVisible(static_cast<HWND>(window)); // 0x7E14E0
#else
	return 0;
#endif
}

} // namespace Platform
