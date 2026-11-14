#include "platform/sleep.h"

#include <chrono>
#include <thread>

namespace Platform {

void (*SleepHandler)(unsigned milliseconds) = nullptr;

void Sleep_For(unsigned milliseconds)
{
	if (SleepHandler != nullptr) {
		SleepHandler(milliseconds);
		return;
	}
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

} // namespace Platform
