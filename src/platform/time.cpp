#include "platform/time.h"

#include <chrono>

unsigned Platform_TimeGetTime()
{
	using namespace std::chrono;
	auto ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
	return static_cast<unsigned>(ms);
}
