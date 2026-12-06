#include "platform/systeminfo.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

unsigned (*Platform::ModuleFileNameHandler)(char *, unsigned) = nullptr;
unsigned (*Platform::TotalPhysicalMemoryHandler)() = nullptr;

unsigned Platform::Module_File_Name(char * buffer, unsigned size)
{
	if (ModuleFileNameHandler != nullptr) {
		return ModuleFileNameHandler(buffer, size);
	}
	if (buffer == nullptr || size == 0) {
		return 0;
	}
#ifdef _WIN32
	// The executable asks for the module 0xB732F0 holds, the game's own:
	// null names the same module.
	return ::GetModuleFileNameA(nullptr, buffer, size);
#else
	ssize_t const length = ::readlink("/proc/self/exe", buffer, size - 1);
	if (length <= 0) {
		buffer[0] = '\0';
		return 0;
	}
	buffer[length] = '\0';
	return static_cast<unsigned>(length);
#endif
}

unsigned Platform::Total_Physical_Memory()
{
	if (TotalPhysicalMemoryHandler != nullptr) {
		return TotalPhysicalMemoryHandler();
	}
#ifdef _WIN32
	MEMORYSTATUS status;
	::GlobalMemoryStatus(&status);
	return static_cast<unsigned>(status.dwTotalPhys);
#else
	long const pages = ::sysconf(_SC_PHYS_PAGES);
	long const pageSize = ::sysconf(_SC_PAGESIZE);
	if (pages <= 0 || pageSize <= 0) {
		return 0;
	}
	unsigned long long const bytes = static_cast<unsigned long long>(pages) * static_cast<unsigned long long>(pageSize);
	return bytes > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<unsigned>(bytes);
#endif
}
