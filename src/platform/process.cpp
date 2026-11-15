#include "platform/process.h"

void * (*Platform::CreateProcessHandler)(char const *, char const *) = nullptr;
unsigned (*Platform::WaitProcessHandler)(void *, unsigned) = nullptr;
int (*Platform::TerminateProcessHandler)(void *, unsigned) = nullptr;

void * Platform::Process_Create(char const * application, char const * commandLine)
{
	return CreateProcessHandler != nullptr ? CreateProcessHandler(application, commandLine) : nullptr;
}

unsigned Platform::Process_Wait(void * process, unsigned milliseconds)
{
	return WaitProcessHandler != nullptr ? WaitProcessHandler(process, milliseconds) : 0;
}

int Platform::Process_Terminate(void * process, unsigned exitCode)
{
	return TerminateProcessHandler != nullptr ? TerminateProcessHandler(process, exitCode) : 1;
}
