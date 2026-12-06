#include "platform/dialogcontrol.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*DialogControlIdHandler)(void * window) = nullptr;

int Get_Dialog_Control_Id(void * window)
{
	if (DialogControlIdHandler != nullptr) {
		return DialogControlIdHandler(window);
	}
#ifdef _WIN32
	return ::GetDlgCtrlID(static_cast<HWND>(window)); // 0x7E13B4
#else
	return 0;
#endif
}

} // namespace Platform
