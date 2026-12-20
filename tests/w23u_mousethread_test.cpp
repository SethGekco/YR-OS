// The mouse thread's start and procedure (wave 23b, upper range):
// WWMouseClass::StartMouseThread and MouseThreadProc over the platform's
// mutex, thread, priority, error-text and sleep shims, whose handlers
// record each call. Expected values by hand from the pseudocode.
#include "library/library.h"
#include "platform/crashprobe.h"
#include "platform/mouse.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "platform/window.h"
#include "ui/mousethreadclass.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

std::vector<std::string> calls;
void * mutexAnswer = nullptr;
void * threadAnswer = nullptr;
int priorityAnswer = 1;
// What the sleep does to the thread's block (the other thread's work).
int sleepsUntilInactive = -1;
bool sleepStops = false;

void * OnMutex(char const * name, unsigned * lastError)
{
	calls.push_back(name == nullptr ? "mutex unnamed" : std::string("mutex ") + name);
	*lastError = 0;
	return mutexAnswer;
}

unsigned (*routineSeen)(void *) = nullptr;
void * parameterSeen = nullptr;

void * OnThread(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags, unsigned * id)
{
	calls.push_back("thread " + std::to_string(stackSize) + " " + std::to_string(flags));
	routineSeen = routine;
	parameterSeen = parameter;
	*id = 77;
	return threadAnswer;
}

int OnPriority(void * thread, int priority)
{
	calls.push_back("priority " + std::to_string(reinterpret_cast<std::uintptr_t>(thread)) + " "
		+ std::to_string(priority));
	return priorityAnswer;
}

unsigned OnLastError()
{
	calls.push_back("last error");
	return 5;
}

unsigned OnFormat(unsigned error, char * buffer, unsigned size)
{
	calls.push_back("format " + std::to_string(error) + " " + std::to_string(size));
	buffer[0] = 'x';
	buffer[1] = '\0';
	return 1;
}

unsigned OnWait(void * thread, unsigned milliseconds)
{
	calls.push_back("wait " + std::to_string(reinterpret_cast<std::uintptr_t>(thread)) + " "
		+ std::to_string(milliseconds));
	return 0;
}

int OnClose(void * thread)
{
	calls.push_back("close " + std::to_string(reinterpret_cast<std::uintptr_t>(thread)));
	return 1;
}

void OnSleep(unsigned milliseconds)
{
	calls.push_back("sleep " + std::to_string(milliseconds));
	if (sleepStops) {
		Game::MouseThread.IsStopped = 1;
	}
	if (sleepsUntilInactive > 0 && --sleepsUntilInactive == 0) {
		Game::MouseThread.IsInactive = 1;
	}
}

void Reset()
{
	calls.clear();
	WWMouseClass::MutexHandle = nullptr;
	WWMouseClass::MouseThreadRunning = 0;
	Game::MouseThread = MouseThreadClass{};
	Game::MouseThread.IsInactive = 9;
	Game::MouseThread.IsStopped = 9;
	Game::MouseThread.CallCount = 9;
	Game::MouseThread.IsThreadCalled = 9;
	Game::MouseThread.Interval = 0x123456789ULL;
	sleepStops = false;
	sleepsUntilInactive = -1;
	priorityAnswer = 1;
}

// VERIFIES 0x7B84F0
void TestStart()
{
	// The mutex made, the block cleared, the thread made and raised.
	Reset();
	mutexAnswer = Handle(0x55);
	threadAnswer = Handle(0x66);
	WWMouseClass::StartMouseThread();
	Check("start: mutex, thread, priority 15", calls == std::vector<std::string>{"mutex unnamed", "thread 4096 0",
		"priority 102 15"});
	Check("start: the procedure and its block", routineSeen == &WWMouseClass::MouseThreadProc
		&& parameterSeen == &Game::MouseThread);
	MouseThreadClass const & block = Game::MouseThread;
	Check("start: the block", block.IsInactive == 0 && block.IsStopped == 0 && block.IsThreadCalled == 0
		&& block.CallCount == 0 && block.Interval == 0x10 && block.ThreadHandle == Handle(0x66) && block.ThreadID == 77);
	Check("start: running, the mutex kept", WWMouseClass::MouseThreadRunning == 1
		&& WWMouseClass::MutexHandle == Handle(0x55));

	// Running already: nothing (the mutex is had).
	calls.clear();
	WWMouseClass::StartMouseThread();
	Check("again: nothing", calls.empty());

	// No mutex can be made: nothing more; asked again next time.
	Reset();
	mutexAnswer = nullptr;
	WWMouseClass::StartMouseThread();
	WWMouseClass::StartMouseThread();
	Check("no mutex: asked twice, no thread", calls == std::vector<std::string>{"mutex unnamed", "mutex unnamed"}
		&& WWMouseClass::MouseThreadRunning == 0 && Game::MouseThread.IsInactive == 9);

	// No thread: the block cleared all the same, not running.
	Reset();
	mutexAnswer = Handle(0x55);
	threadAnswer = nullptr;
	WWMouseClass::StartMouseThread();
	Check("no thread: not running", calls == std::vector<std::string>{"mutex unnamed", "thread 4096 0"}
		&& WWMouseClass::MouseThreadRunning == 0 && Game::MouseThread.Interval == 0x10
		&& Game::MouseThread.IsStopped == 0);

	// The mutex had already: not made again.
	Reset();
	WWMouseClass::MutexHandle = Handle(0x56);
	threadAnswer = Handle(0x67);
	WWMouseClass::StartMouseThread();
	Check("mutex had: the thread only", calls == std::vector<std::string>{"thread 4096 0", "priority 103 15"}
		&& WWMouseClass::MutexHandle == Handle(0x56));

	// The priority refused: the error's text asked for (a 0x400 buffer),
	// then the thread waited for until it stopped (here the first sleep
	// sees it stop), five seconds, closed; not running.
	Reset();
	mutexAnswer = Handle(0x55);
	threadAnswer = Handle(0x66);
	priorityAnswer = 0;
	sleepStops = true;
	WWMouseClass::StartMouseThread();
	Check("priority refused: the steps", calls == std::vector<std::string>{"mutex unnamed", "thread 4096 0",
		"priority 102 15", "last error", "format 5 1024", "sleep 0", "wait 102 5000", "close 102"});
	Check("priority refused: not running", WWMouseClass::MouseThreadRunning == 0);

	// LIBRARY Delta6 (Phobos 0.5's change): every millisecond.
	Reset();
	mutexAnswer = Handle(0x55);
	threadAnswer = Handle(0x66);
	Library::Select(Library::Id::Delta6);
	WWMouseClass::StartMouseThread();
	Library::Clear();
	Check("delta6: an interval of 1", Game::MouseThread.Interval == 1 && WWMouseClass::MouseThreadRunning == 1);
}

// VERIFIES 0x7B8610
void TestProcedure()
{
	// Asked to end before it began: the flags only.
	Reset();
	Game::MouseThread.IsInactive = 1;
	Game::MouseThread.CallCount = 0;
	Check("procedure ended at once: 0", WWMouseClass::MouseThreadProc(&Game::MouseThread) == 0);
	Check("procedure ended at once: the flags", Game::MouseThread.IsThreadCalled == 1
		&& Game::MouseThread.IsStopped == 1 && Game::MouseThread.CallCount == 0 && calls.empty());

	// Three rounds (no active mouse): the mutex taken and given back each
	// round, a sleep of the interval (its low dword), the count up; the
	// third sleep asks it to end.
	Reset();
	Game::MouseThread.IsInactive = 0;
	Game::MouseThread.CallCount = 0;
	Game::MouseThread.Interval = 0x100000020ULL;
	sleepsUntilInactive = 3;
	WWMouseClass * const savedActive = WWMouseClass::ActiveMouse;
	WWMouseClass::ActiveMouse = nullptr;
	int const locks = Platform::Mouse_LocksTaken;
	Check("procedure rounds: 0", WWMouseClass::MouseThreadProc(&Game::MouseThread) == 0);
	Check("procedure rounds: three sleeps of 32", calls == std::vector<std::string>{"sleep 32", "sleep 32", "sleep 32"});
	Check("procedure rounds: counted, stopped", Game::MouseThread.CallCount == 3 && Game::MouseThread.IsStopped == 1
		&& Game::MouseThread.IsThreadCalled == 1);
	Check("procedure rounds: the mutex each round", Platform::Mouse_LocksTaken == locks + 3
		&& Platform::Mouse_LockDepth == 0);
	WWMouseClass::ActiveMouse = savedActive;
}

} // namespace

int main()
{
	Platform::CreateMutexHandler = OnMutex;
	Platform::ThreadCreateHandler = OnThread;
	Platform::ThreadPriorityHandler = OnPriority;
	Platform::LastErrorHandler = OnLastError;
	Platform::FormatMessageHandler = OnFormat;
	Platform::ThreadWaitHandler = OnWait;
	Platform::ThreadCloseHandler = OnClose;
	Platform::SleepHandler = OnSleep;
	TestStart();
	TestProcedure();
	WWMouseClass::MutexHandle = nullptr;
	WWMouseClass::MouseThreadRunning = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_mousethread: all passed\n");
	return 0;
}
