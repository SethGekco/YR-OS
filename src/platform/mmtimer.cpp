#include "platform/mmtimer.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <mmsystem.h>

#include <map>
#include <mutex>
#endif

namespace Platform {

unsigned (*TimeBeginPeriodHandler)(unsigned period) = nullptr;
unsigned (*TimeEndPeriodHandler)(unsigned period) = nullptr;
unsigned (*TimeSetEventHandler)(unsigned delay, unsigned resolution, TimeCallback callback, std::uintptr_t user,
	unsigned flags) = nullptr;
unsigned (*TimeKillEventHandler)(unsigned id) = nullptr;

#ifdef _WIN32

namespace {

// What the trampoline hands on to: the converted callback and its user
// word (the system's user word is this record).
struct Timer
{
	TimeCallback Callback;
	std::uintptr_t User;
};

std::mutex & Timers_Lock()
{
	static std::mutex lock;
	return lock;
}

// The records of the timers made, by id, freed when the timer is killed
// (a one-shot timer nobody kills keeps its few bytes).
std::map<unsigned, Timer *> & Timers()
{
	static std::map<unsigned, Timer *> timers;
	return timers;
}

void CALLBACK Timer_Trampoline(UINT id, UINT message, DWORD_PTR user, DWORD_PTR word1, DWORD_PTR word2)
{
	Timer const * const timer = reinterpret_cast<Timer const *>(user);
	timer->Callback(id, message, timer->User, word1, word2);
}

} // namespace

#endif

unsigned Time_Begin_Period(unsigned period)
{
	if (TimeBeginPeriodHandler != nullptr) {
		return TimeBeginPeriodHandler(period);
	}
#ifdef _WIN32
	return ::timeBeginPeriod(period); // 0x7E1538
#else
	return 0;
#endif
}

unsigned Time_End_Period(unsigned period)
{
	if (TimeEndPeriodHandler != nullptr) {
		return TimeEndPeriodHandler(period);
	}
#ifdef _WIN32
	return ::timeEndPeriod(period); // 0x7E152C
#else
	return 0;
#endif
}

unsigned Time_Set_Event(unsigned delay, unsigned resolution, TimeCallback callback, std::uintptr_t user,
	unsigned flags)
{
	if (TimeSetEventHandler != nullptr) {
		return TimeSetEventHandler(delay, resolution, callback, user, flags);
	}
#ifdef _WIN32
	Timer * const timer = new Timer{callback, user};
	// The lock is held until the id is recorded, so a kill from the first
	// callback finds the record.
	std::lock_guard<std::mutex> const hold(Timers_Lock());
	MMRESULT const id = ::timeSetEvent(delay, resolution, Timer_Trampoline, reinterpret_cast<DWORD_PTR>(timer),
		flags); // 0x7E1534
	if (id == 0) {
		delete timer;
		return 0;
	}
	Timers()[id] = timer;
	return id;
#else
	return 0;
#endif
}

unsigned Time_Kill_Event(unsigned id)
{
	if (TimeKillEventHandler != nullptr) {
		return TimeKillEventHandler(id);
	}
#ifdef _WIN32
	MMRESULT const result = ::timeKillEvent(id); // 0x7E1528
	if (result == TIMERR_NOERROR) {
		std::lock_guard<std::mutex> const hold(Timers_Lock());
		auto const found = Timers().find(id);
		if (found != Timers().end()) {
			delete found->second;
			Timers().erase(found);
		}
	}
	return result;
#else
	return 0;
#endif
}

} // namespace Platform
