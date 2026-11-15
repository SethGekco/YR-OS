#include "platform/perfcounter.h"

#include <chrono>

namespace Platform {

bool (*QueryPerformanceFrequencyHandler)(long long * frequency) = nullptr;
bool (*QueryPerformanceCounterHandler)(long long * count) = nullptr;

bool Query_Performance_Frequency(long long * frequency)
{
	if (QueryPerformanceFrequencyHandler != nullptr) {
		return QueryPerformanceFrequencyHandler(frequency);
	}
	*frequency = 1000000000LL;
	return true;
}

bool Query_Performance_Counter(long long * count)
{
	if (QueryPerformanceCounterHandler != nullptr) {
		return QueryPerformanceCounterHandler(count);
	}
	using namespace std::chrono;
	*count = static_cast<long long>(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
	return true;
}

} // namespace Platform
