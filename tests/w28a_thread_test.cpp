// The thread shim's Windows path (wave 28a, platform/thread.h):
// CreateThread with a converted routine (reached through the shim's
// __stdcall trampoline), SetThreadPriority, WaitForSingleObject and
// CloseHandle. On Windows each default (no handler) is checked against
// what the API answers directly; on the host the host's answers.
// Expected values by hand.
#include "platform/thread.h"

#include <cstdio>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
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

void * Fake_Create(unsigned, unsigned (*)(void *), void *, unsigned, unsigned * id)
{
	*id = 77;
	return reinterpret_cast<void *>(0x1234);
}

void TestHandlersFirst()
{
	Platform::ThreadCreateHandler = Fake_Create;
	unsigned id = 0;
	Check("thread: the handler first", Platform::Thread_Create(0x1000, nullptr, nullptr, 0, &id)
		== reinterpret_cast<void *>(0x1234) && id == 77);
	Platform::ThreadCreateHandler = nullptr;
}

#ifdef _WIN32

struct Block
{
	int Value = 0;
	unsigned SeenId = 0;
	HANDLE Go = nullptr;
};

// The converted routine's signature (no __stdcall).
unsigned Routine(void * parameter)
{
	Block * const block = static_cast<Block *>(parameter);
	block->SeenId = ::GetCurrentThreadId();
	if (block->Go != nullptr) {
		::WaitForSingleObject(block->Go, INFINITE);
	}
	block->Value = 7;
	return 42;
}

void TestThread()
{
	Block block;
	unsigned id = 0;
	// The executable's arguments (0x1000 bytes of stack), made suspended
	// here (CREATE_SUSPENDED) so the priority can be read before it runs.
	void * const thread = Platform::Thread_Create(0x1000, Routine, &block, CREATE_SUSPENDED, &id);
	Check("thread: made", thread != nullptr);
	if (thread == nullptr) {
		return;
	}
	Check("thread: its id", id != 0 && id == ::GetThreadId(thread));
	Check("thread: not run yet (suspended)", block.Value == 0);
	Check("thread: priority set", Platform::Thread_SetPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL) != 0);
	Check("thread: the priority it has", ::GetThreadPriority(thread) == THREAD_PRIORITY_ABOVE_NORMAL);
	::ResumeThread(thread);
	Check("thread: ended within the wait", Platform::Thread_Wait(thread, 5000) == WAIT_OBJECT_0);
	DWORD code = 0;
	::GetExitCodeThread(thread, &code);
	Check("thread: the routine's answer is the exit code", code == 42);
	Check("thread: the routine ran with its parameter", block.Value == 7);
	Check("thread: on its own thread", block.SeenId == id);
	Check("thread: the handle given back", Platform::Thread_Close(thread) != 0);

	// A thread that waits: the wait times out, then ends.
	Block waiting;
	waiting.Go = ::CreateEventA(nullptr, TRUE, FALSE, nullptr);
	void * const second = Platform::Thread_Create(0x1000, Routine, &waiting, 0, &id);
	Check("thread: a second made", second != nullptr);
	if (second != nullptr) {
		Check("thread: still running", Platform::Thread_Wait(second, 20) == WAIT_TIMEOUT);
		::SetEvent(waiting.Go);
		Check("thread: then ended", Platform::Thread_Wait(second, 5000) == WAIT_OBJECT_0);
		Check("thread: closed", Platform::Thread_Close(second) != 0);
	}
	::CloseHandle(waiting.Go);
	Check("thread: priority of no thread refused",
		Platform::Thread_SetPriority(nullptr, 1) == ::SetThreadPriority(nullptr, 1) && ::SetThreadPriority(nullptr, 1) == 0);
}

#else

unsigned Never(void *)
{
	return 0;
}

void TestHost()
{
	unsigned id = 5;
	Check("host: no thread", Platform::Thread_Create(0x1000, Never, nullptr, 0, &id) == nullptr && id == 5);
	Check("host: priority 1", Platform::Thread_SetPriority(nullptr, 2) == 1);
	Check("host: an ended thread", Platform::Thread_Wait(nullptr, 100) == 0);
	Check("host: closed", Platform::Thread_Close(nullptr) == 1);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
#ifdef _WIN32
	TestThread();
#else
	TestHost();
#endif
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
