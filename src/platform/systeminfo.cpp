#include "platform/systeminfo.h"

#include <unistd.h>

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
	ssize_t const length = ::readlink("/proc/self/exe", buffer, size - 1);
	if (length <= 0) {
		buffer[0] = '\0';
		return 0;
	}
	buffer[length] = '\0';
	return static_cast<unsigned>(length);
}

unsigned Platform::Total_Physical_Memory()
{
	if (TotalPhysicalMemoryHandler != nullptr) {
		return TotalPhysicalMemoryHandler();
	}
	long const pages = ::sysconf(_SC_PHYS_PAGES);
	long const pageSize = ::sysconf(_SC_PAGESIZE);
	if (pages <= 0 || pageSize <= 0) {
		return 0;
	}
	unsigned long long const bytes = static_cast<unsigned long long>(pages) * static_cast<unsigned long long>(pageSize);
	return bytes > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<unsigned>(bytes);
}
