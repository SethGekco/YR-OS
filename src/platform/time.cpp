#include "platform/time.h"

#include <chrono>

unsigned (*TimeGetTimeHandler)() = nullptr;

unsigned Platform_TimeGetTime()
{
	if (TimeGetTimeHandler != nullptr) {
		return TimeGetTimeHandler();
	}
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
}
