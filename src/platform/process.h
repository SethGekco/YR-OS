#pragma once

// Platform shim, not a conversion: the KERNEL32 calls with which the
// internet game's host starts and stops the route server, a second program
// (mphmd.exe; OwnerTalkClass), and View_Html_External and the WOL shell
// start theirs. The handler a test installs answers first; without one,
// on Windows the real calls. The host has no such program: without a
// handler no program starts and none runs.
//   CreateProcessA (0x7E10DC): the program `application` started with
//   `commandLine` (copied: CreateProcessA may write to it). The executable
//   passes no attributes and inherits no handles; the call sites differ in
//   the rest, which the caller passes: the creation `flags` (0x200
//   CREATE_NEW_PROCESS_GROUP for the route server, 0x663FED; 0 for
//   View_Html_External, 0x551779, and the WOL shell, 0x77DDAE) and the
//   start-up information (`ownStartupInfo`: the program's own, from
//   GetStartupInfoA 0x7E1264, for the route server; else a zeroed
//   STARTUPINFOA with cb 0x44). The new process's handle, null when it
//   could not start (always on the host without a handler). The new
//   thread's handle goes to `*thread` when `thread` is not null; with null
//   it stays open, as none of the three callers closes it (quirk kept: a
//   handle left behind per start).
//   WaitForMultipleObjects (0x7E113C) on one process handle, not all,
//   `milliseconds` long: 0 (WAIT_OBJECT_0) when the program has ended,
//   0x102 (WAIT_TIMEOUT) when it still runs; 0 on the host.
//   TerminateProcess (0x7E11B0) with the exit code 0: nonzero when the
//   program was stopped; 1 on the host.
namespace Platform {

// CREATE_NEW_PROCESS_GROUP, the route server's creation flag.
constexpr unsigned CreateNewProcessGroup = 0x200;

void * Process_Create(char const * application, char const * commandLine, unsigned flags, bool ownStartupInfo,
	void ** thread);
extern void * (*CreateProcessHandler)(char const * application, char const * commandLine, unsigned flags,
	bool ownStartupInfo, void ** thread);

unsigned Process_Wait(void * process, unsigned milliseconds);
extern unsigned (*WaitProcessHandler)(void * process, unsigned milliseconds);

int Process_Terminate(void * process, unsigned exitCode);
extern int (*TerminateProcessHandler)(void * process, unsigned exitCode);

} // namespace Platform
