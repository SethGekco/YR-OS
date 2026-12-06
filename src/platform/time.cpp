#include "platform/time.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <mmsystem.h>
#else
#include <chrono>
#endif

unsigned (*TimeGetTimeHandler)() = nullptr;

unsigned Platform_TimeGetTime()
{
	if (TimeGetTimeHandler != nullptr) {
		return TimeGetTimeHandler();
	}
#ifdef _WIN32
	return ::timeGetTime(); // 0x7E1530
#else
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
#endif
}
