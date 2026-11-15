#pragma once

// Platform shim, not a conversion: the KERNEL32 calls with which the
// internet game's host starts and stops the route server, a second program
// (mphmd.exe; OwnerTalkClass). The host has no such program: without a
// handler a test installs, no program starts and none runs.
//   CreateProcessA (0x7E10DC): the program `application` started with
//   `commandLine` (the executable passes no attributes, no handles, the
//   flags 0x200 CREATE_NEW_PROCESS_GROUP and its own start-up information,
//   GetStartupInfoA 0x7E1264, which has no effect here); the new process's
//   handle, null when it could not start (0 without a handler).
//   WaitForMultipleObjects (0x7E113C) on one process handle, not all,
//   `milliseconds` long: 0 (WAIT_OBJECT_0) when the program has ended,
//   0x102 (WAIT_TIMEOUT) when it still runs; 0 without a handler.
//   TerminateProcess (0x7E11B0) with the exit code 0: nonzero when the
//   program was stopped; 1 without a handler.
namespace Platform {

void * Process_Create(char const * application, char const * commandLine);
extern void * (*CreateProcessHandler)(char const * application, char const * commandLine);

unsigned Process_Wait(void * process, unsigned milliseconds);
extern unsigned (*WaitProcessHandler)(void * process, unsigned milliseconds);

int Process_Terminate(void * process, unsigned exitCode);
extern int (*TerminateProcessHandler)(void * process, unsigned exitCode);

} // namespace Platform
