// The clock shims' Windows paths (wave 28a): timeGetTime
// (platform/time.h), the performance counter (platform/perfcounter.h) and
// the millisecond clock's frequency (runtime/millisecondtimerclass.h),
// Sleep (platform/sleep.h) and the multimedia timer (platform/mmtimer.h).
// On Windows each default (no handler) is checked against what the API
// answers directly or the effect it leaves; on the host the host's
// stand-ins. Expected values by hand.
#include "platform/mmtimer.h"
#include "platform/perfcounter.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "runtime/millisecondtimerclass.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <mmsystem.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Fixed_Time()
{
	return 1234;
}

void TestHandlersFirst()
{
	TimeGetTimeHandler = Fixed_Time;
	Check("time: the handler first", Platform_TimeGetTime() == 1234);
	TimeGetTimeHandler = nullptr;
	Platform::TimeBeginPeriodHandler = [](unsigned period) { return period + 1; };
	Check("mmtimer: the handler first", Platform::Time_Begin_Period(5) == 6);
	Platform::TimeBeginPeriodHandler = nullptr;
}

#ifdef _WIN32

std::atomic<int> ticks{0};
std::atomic<unsigned> tickId{0};
std::atomic<unsigned> tickMessage{99};
std::atomic<std::uintptr_t> tickUser{0};

// The converted callback's signature (no __stdcall): the trampoline hands
// on to it.
void Tick(unsigned id, unsigned message, std::uintptr_t user, std::uintptr_t, std::uintptr_t)
{
	tickId = id;
	tickMessage = message;
	tickUser = user;
	++ticks;
}

void TestTime()
{
	unsigned const before = ::timeGetTime();
	unsigned const shim = Platform_TimeGetTime();
	unsigned const after = ::timeGetTime();
	Check("time: timeGetTime's own clock", shim - before <= after - before);
}

void TestCounter()
{
	LARGE_INTEGER frequency;
	::QueryPerformanceFrequency(&frequency);
	long long shimFrequency = 0;
	Check("perfcounter: frequency answered", Platform::Query_Performance_Frequency(&shimFrequency));
	Check("perfcounter: QueryPerformanceFrequency's", shimFrequency == frequency.QuadPart);
	LARGE_INTEGER before;
	LARGE_INTEGER after;
	::QueryPerformanceCounter(&before);
	long long count = 0;
	Check("perfcounter: counter answered", Platform::Query_Performance_Counter(&count));
	::QueryPerformanceCounter(&after);
	Check("perfcounter: QueryPerformanceCounter's", before.QuadPart <= count && count <= after.QuadPart);

	unsigned long long clockFrequency = 0;
	Check("millisecond clock: a counter", Platform::PerformanceFrequency(&clockFrequency));
	Check("millisecond clock: its frequency", clockFrequency == static_cast<unsigned long long>(frequency.QuadPart));
	// The clock made at startup asked the real counter (the frequency set
	// before the static objects were made).
	double const expected = static_cast<double>(frequency.QuadPart) * 0.001;
	Check("millisecond clock: the startup object asked it",
		std::fabs(MillisecondTimerClass::Lighting.TicksPerMillisecond - expected) <= expected * 1e-9);
}

void TestSleep()
{
	unsigned const before = ::timeGetTime();
	Platform::Sleep_For(60);
	unsigned const waited = ::timeGetTime() - before;
	Check("sleep: about 60 ms", waited >= 45 && waited < 5000);
}

void TestTimer()
{
	Check("mmtimer: period 1", Platform::Time_Begin_Period(1) == TIMERR_NOERROR);
	Check("mmtimer: period 1 given back", Platform::Time_End_Period(1) == TIMERR_NOERROR);
	// A period of 0 is refused, as timeBeginPeriod itself refuses it.
	unsigned const direct = ::timeBeginPeriod(0);
	Check("mmtimer: period 0 refused", Platform::Time_Begin_Period(0) == direct && direct == 0x61);

	// The executable's timer: 16 ms, resolution 1, periodic.
	unsigned const id = Platform::Time_Set_Event(16, 1, Tick, 0x5A5A1234u, 1);
	Check("mmtimer: a timer made", id != 0);
	for (int wait = 0; wait < 200 && ticks < 3; ++wait) {
		::Sleep(10);
	}
	Check("mmtimer: it fires again and again", ticks >= 3);
	Check("mmtimer: the callback gets its id", tickId == id);
	Check("mmtimer: message 0", tickMessage == 0);
	Check("mmtimer: the user word handed on", tickUser == 0x5A5A1234u);
	Check("mmtimer: killed", Platform::Time_Kill_Event(id) == TIMERR_NOERROR);
	int const atKill = ticks;
	::Sleep(100);
	Check("mmtimer: no tick after the kill", ticks == atKill);
	Check("mmtimer: killed twice refused", Platform::Time_Kill_Event(id) != TIMERR_NOERROR);

	// One shot (flags 0).
	ticks = 0;
	unsigned const once = Platform::Time_Set_Event(10, 1, Tick, 7, 0);
	Check("mmtimer: a one-shot timer", once != 0);
	for (int wait = 0; wait < 100 && ticks < 1; ++wait) {
		::Sleep(10);
	}
	::Sleep(100);
	Check("mmtimer: one tick", ticks == 1 && tickUser == 7);
}

#else

void TestHost()
{
	unsigned const first = Platform_TimeGetTime();
	Platform::Sleep_For(20);
	unsigned const second = Platform_TimeGetTime();
	Check("host: Sleep_For waits", second - first >= 20 && second - first < 5000);
	long long frequency = 0;
	Check("host: a nanosecond counter", Platform::Query_Performance_Frequency(&frequency) && frequency == 1000000000LL);
	long long a = 0;
	long long b = 0;
	Platform::Query_Performance_Counter(&a);
	Platform::Query_Performance_Counter(&b);
	Check("host: the counter runs forward", b >= a);
	unsigned long long clockFrequency = 99;
	Check("host: the millisecond clock has no counter", !Platform::PerformanceFrequency(&clockFrequency)
		&& clockFrequency == 0);
	Check("host: the startup clock is 1.0", MillisecondTimerClass::Lighting.TicksPerMillisecond == 1.0);
	Check("host: periods", Platform::Time_Begin_Period(1) == 0 && Platform::Time_End_Period(1) == 0);
	Check("host: no timer", Platform::Time_Set_Event(16, 1, nullptr, 0, 1) == 0);
	Check("host: kill answers 0", Platform::Time_Kill_Event(5) == 0);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#ifdef _WIN32
	TestTime();
	TestCounter();
	TestSleep();
	TestTimer();
#else
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
