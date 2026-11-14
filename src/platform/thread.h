#pragma once

// Platform shim, not a conversion: the Windows thread calls the session
// recorder makes on its streamer thread: CreateThread (the import at
// 0x7E11F8) and SetThreadPriority (0x7E11FC) in its set-up
// (SessionIpb::Set_Up, 0x53DE00), WaitForSingleObject (0x7E11DC) and
// CloseHandle (0x7E11E0) on the thread's handle in its take-down
// (SessionIpb::Take_Down, 0x53E1D0). The host starts no thread, so a test
// installs handlers that stand for the system; without one the calls
// answer what Windows answers when no thread can be made or for a thread
// that has ended (see each one).
// Windows' Sleep is platform/sleep.h.
namespace Platform {

// CreateThread: `routine` run with `parameter` on a new thread of
// `stackSize` bytes of stack (`flags` as Windows takes them), its id into
// `*threadId`; the thread's handle, null when none was made. Without a
// handler: null (no thread).
void * Thread_Create(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags,
	unsigned * threadId);
extern void * (*ThreadCreateHandler)(unsigned stackSize, unsigned (*routine)(void *), void * parameter,
	unsigned flags, unsigned * threadId);

// SetThreadPriority: nonzero when the priority was set. Without a handler:
// 1.
int Thread_SetPriority(void * thread, int priority);
extern int (*ThreadPriorityHandler)(void * thread, int priority);

// WaitForSingleObject: waits up to `milliseconds` for `thread` to end;
// WAIT_OBJECT_0 (0) when it did. Without a handler: 0.
unsigned Thread_Wait(void * thread, unsigned milliseconds);
extern unsigned (*ThreadWaitHandler)(void * thread, unsigned milliseconds);

// CloseHandle: the handle is given back; nonzero when it was. Without a
// handler: 1.
int Thread_Close(void * thread);
extern int (*ThreadCloseHandler)(void * thread);

} // namespace Platform
