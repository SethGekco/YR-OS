#include "platform/systemcall.h"
#include "platform/thread.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void * (*ThreadCreateHandler)(unsigned stackSize, unsigned (OPENYR_CALLBACK * routine)(void *), void * parameter, unsigned flags,
	unsigned * threadId) = nullptr;
int (*ThreadPriorityHandler)(void * thread, int priority) = nullptr;
unsigned (*ThreadWaitHandler)(void * thread, unsigned milliseconds) = nullptr;
int (*ThreadCloseHandler)(void * thread) = nullptr;

#ifdef _WIN32

namespace {

// What the trampoline hands on to: the converted routine and its
// parameter (the system's parameter is this record, freed by the thread
// as it starts).
struct Start
{
	unsigned (OPENYR_CALLBACK * Routine)(void *);
	void * Parameter;
};

DWORD WINAPI Thread_Trampoline(LPVOID parameter)
{
	Start const start = *static_cast<Start *>(parameter);
	delete static_cast<Start *>(parameter);
	return start.Routine(start.Parameter);
}

} // namespace

#endif

void * Thread_Create(unsigned stackSize, unsigned (OPENYR_CALLBACK * routine)(void *), void * parameter, unsigned flags,
	unsigned * threadId)
{
	if (ThreadCreateHandler != nullptr) {
		return ThreadCreateHandler(stackSize, routine, parameter, flags, threadId);
	}
#ifdef _WIN32
	// The executable passes no security attributes (null).
	Start * const start = new Start{routine, parameter};
	DWORD id = 0;
	HANDLE const thread = ::CreateThread(nullptr, stackSize, Thread_Trampoline, start, flags, &id); // 0x7E11F8
	if (thread == nullptr) {
		delete start;
	} else if (threadId != nullptr) {
		*threadId = id;
	}
	return thread;
#else
	return nullptr;
#endif
}

int Thread_SetPriority(void * thread, int priority)
{
	if (ThreadPriorityHandler != nullptr) {
		return ThreadPriorityHandler(thread, priority);
	}
#ifdef _WIN32
	return ::SetThreadPriority(thread, priority); // 0x7E11FC
#else
	return 1;
#endif
}

unsigned Thread_Wait(void * thread, unsigned milliseconds)
{
	if (ThreadWaitHandler != nullptr) {
		return ThreadWaitHandler(thread, milliseconds);
	}
#ifdef _WIN32
	return ::WaitForSingleObject(thread, milliseconds); // 0x7E11DC
#else
	return 0;
#endif
}

int Thread_Close(void * thread)
{
	if (ThreadCloseHandler != nullptr) {
		return ThreadCloseHandler(thread);
	}
#ifdef _WIN32
	return ::CloseHandle(thread); // 0x7E11E0
#else
	return 1;
#endif
}

} // namespace Platform
