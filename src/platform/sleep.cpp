#include "platform/sleep.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#else
#include <chrono>
#include <thread>
#endif

namespace Platform {

void (*SleepHandler)(unsigned milliseconds) = nullptr;

void Sleep_For(unsigned milliseconds)
{
	if (SleepHandler != nullptr) {
		SleepHandler(milliseconds);
		return;
	}
#ifdef _WIN32
	::Sleep(milliseconds); // 0x7E11F0
#else
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
#endif
}

} // namespace Platform
