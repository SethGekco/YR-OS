#include "platform/affinity.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

int (*Platform::SetAffinityHandler)(unsigned) = nullptr;

int Platform::Set_Process_Affinity(unsigned mask)
{
	if (SetAffinityHandler != nullptr) {
		return SetAffinityHandler(mask);
	}
#ifdef _WIN32
	return SetProcessAffinityMask(GetCurrentProcess(), static_cast<DWORD_PTR>(mask)) ? 1 : 0;
#else
	(void)mask;
	return 0;
#endif
}
