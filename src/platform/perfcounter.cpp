#include "platform/perfcounter.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include "runtime/millisecondtimerclass.h"
#else
#include <chrono>
#endif

namespace Platform {

bool (*QueryPerformanceFrequencyHandler)(long long * frequency) = nullptr;
bool (*QueryPerformanceCounterHandler)(long long * count) = nullptr;

bool Query_Performance_Frequency(long long * frequency)
{
	if (QueryPerformanceFrequencyHandler != nullptr) {
		return QueryPerformanceFrequencyHandler(frequency);
	}
#ifdef _WIN32
	LARGE_INTEGER value;
	value.QuadPart = 0;
	BOOL const ok = ::QueryPerformanceFrequency(&value); // 0x7E11D8
	*frequency = value.QuadPart;
	return ok != 0;
#else
	*frequency = 1000000000LL;
	return true;
#endif
}

bool Query_Performance_Counter(long long * count)
{
	if (QueryPerformanceCounterHandler != nullptr) {
		return QueryPerformanceCounterHandler(count);
	}
#ifdef _WIN32
	LARGE_INTEGER value;
	value.QuadPart = 0;
	BOOL const ok = ::QueryPerformanceCounter(&value); // 0x7E11D4
	*count = value.QuadPart;
	return ok != 0;
#else
	using namespace std::chrono;
	*count = static_cast<long long>(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
	return true;
#endif
}

} // namespace Platform

#ifdef _WIN32

namespace {

// Platform::PerformanceFrequency (runtime/millisecondtimerclass.h) on
// Windows: the real QueryPerformanceFrequency (0x7E11D8).
bool Windows_Performance_Frequency(unsigned long long * frequency)
{
	LARGE_INTEGER value;
	value.QuadPart = 0;
	BOOL const ok = ::QueryPerformanceFrequency(&value);
	*frequency = ok != 0 ? static_cast<unsigned long long>(value.QuadPart) : 0;
	return ok != 0;
}

// Modelling: the pointer's own default (in millisecondtimerclass.cpp, a
// conversion's file) is the host's "no counter". The clock at 0x884D88
// asks at startup (initializer 0x40D310), so the real call is put in
// before any static object of the default priority is made.
struct UseWindowsPerformanceFrequency
{
	UseWindowsPerformanceFrequency()
	{
		Platform::PerformanceFrequency = Windows_Performance_Frequency;
	}
};
__attribute__((init_priority(101))) UseWindowsPerformanceFrequency const WindowsPerformanceFrequency;

} // namespace

#endif
