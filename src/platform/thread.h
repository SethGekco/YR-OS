#pragma once

// Platform shim, not a conversion: the Windows thread calls the session
// recorder's take-down (SessionIpb::Take_Down, 0x53E1D0) makes on its
// streamer thread: WaitForSingleObject (the import at 0x7E11DC) and
// CloseHandle (0x7E11E0) on the thread's handle. The host starts no
// streamer thread (the set-up, 0x53DE00, is not converted; CreateThread
// 0x7E11F8 and SetThreadPriority 0x7E11FC join this shim with it), so a
// test installs handlers that stand for the system; without one the calls
// answer what Windows answers for a thread that has ended (see each one).
// Windows' Sleep is platform/sleep.h.
namespace Platform {

// WaitForSingleObject: waits up to `milliseconds` for `thread` to end;
// WAIT_OBJECT_0 (0) when it did. Without a handler: 0.
unsigned Thread_Wait(void * thread, unsigned milliseconds);
extern unsigned (*ThreadWaitHandler)(void * thread, unsigned milliseconds);

// CloseHandle: the handle is given back; nonzero when it was. Without a
// handler: 1.
int Thread_Close(void * thread);
extern int (*ThreadCloseHandler)(void * thread);

} // namespace Platform
