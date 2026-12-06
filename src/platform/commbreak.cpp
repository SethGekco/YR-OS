#include "platform/commbreak.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <cstdint>
#endif

namespace Platform {

bool (*CommBreakHandler)(int handle, bool on) = nullptr;

#ifdef _WIN32
namespace {

HANDLE Native(int handle)
{
	return reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(handle));
}

} // namespace
#endif

bool Set_Comm_Break(int handle)
{
	if (CommBreakHandler != nullptr) {
		return CommBreakHandler(handle, true);
	}
#ifdef _WIN32
	return ::SetCommBreak(Native(handle)) != FALSE; // 0x7E1118
#else
	return false;
#endif
}

bool Clear_Comm_Break(int handle)
{
	if (CommBreakHandler != nullptr) {
		return CommBreakHandler(handle, false);
	}
#ifdef _WIN32
	return ::ClearCommBreak(Native(handle)) != FALSE; // 0x7E1114
#else
	return false;
#endif
}

} // namespace Platform
