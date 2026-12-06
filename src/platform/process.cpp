#include "platform/process.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <cstring>
#include <string>
#endif

void * (*Platform::CreateProcessHandler)(char const *, char const *, unsigned, bool, void **) = nullptr;
unsigned (*Platform::WaitProcessHandler)(void *, unsigned) = nullptr;
int (*Platform::TerminateProcessHandler)(void *, unsigned) = nullptr;

void * Platform::Process_Create(char const * application, char const * commandLine, unsigned flags,
	bool ownStartupInfo, void ** thread)
{
	if (CreateProcessHandler != nullptr) {
		return CreateProcessHandler(application, commandLine, flags, ownStartupInfo, thread);
	}
#ifdef _WIN32
	STARTUPINFOA start;
	std::memset(&start, 0, sizeof start);
	start.cb = sizeof start; // 0x44
	if (ownStartupInfo) {
		::GetStartupInfoA(&start); // 0x7E1264
	}
	std::string command = commandLine != nullptr ? commandLine : "";
	PROCESS_INFORMATION info;
	std::memset(&info, 0, sizeof info);
	if (!::CreateProcessA(application, commandLine != nullptr ? command.data() : nullptr, nullptr, nullptr, FALSE,
			flags, nullptr, nullptr, &start, &info)) { // 0x7E10DC
		return nullptr;
	}
	if (thread != nullptr) {
		*thread = info.hThread;
	}
	return info.hProcess;
#else
	(void)application;
	(void)commandLine;
	(void)flags;
	(void)ownStartupInfo;
	(void)thread;
	return nullptr;
#endif
}

unsigned Platform::Process_Wait(void * process, unsigned milliseconds)
{
	if (WaitProcessHandler != nullptr) {
		return WaitProcessHandler(process, milliseconds);
	}
#ifdef _WIN32
	HANDLE handles[1] = {static_cast<HANDLE>(process)};
	return ::WaitForMultipleObjects(1, handles, FALSE, milliseconds); // 0x7E113C
#else
	return 0;
#endif
}

int Platform::Process_Terminate(void * process, unsigned exitCode)
{
	if (TerminateProcessHandler != nullptr) {
		return TerminateProcessHandler(process, exitCode);
	}
#ifdef _WIN32
	return ::TerminateProcess(static_cast<HANDLE>(process), exitCode); // 0x7E11B0
#else
	return 1;
#endif
}
