// Platform shim, not a conversion: platform/tempfile.h.

#include "platform/tempfile.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#else
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Platform {

unsigned (*WindowsDirectoryHandler)(char * buffer, unsigned size) = nullptr;
unsigned (*TempFileNameHandler)(char const * directory, char const * prefix, unsigned unique, char * buffer) = nullptr;

unsigned Windows_Directory(char * buffer, unsigned size)
{
	if (WindowsDirectoryHandler != nullptr) {
		return WindowsDirectoryHandler(buffer, size);
	}
#ifdef _WIN32
	return ::GetWindowsDirectoryA(buffer, size); // 0x7E10E8
#else
	char const * directory = std::getenv("TMPDIR");
	if (directory == nullptr || directory[0] == '\0') {
		directory = "/tmp";
	}
	std::size_t const length = std::strlen(directory);
	if (buffer == nullptr || length + 1 > size) {
		return 0;
	}
	std::memcpy(buffer, directory, length + 1);
	return static_cast<unsigned>(length);
#endif
}

unsigned Temp_File_Name(char const * directory, char const * prefix, unsigned unique, char * buffer)
{
	if (TempFileNameHandler != nullptr) {
		return TempFileNameHandler(directory, prefix, unique, buffer);
	}
#ifdef _WIN32
	return ::GetTempFileNameA(directory, prefix, unique, buffer); // 0x7E10E4
#else
	if (unique != 0) {
		std::snprintf(buffer, 260, "%s/%.3s%X.tmp", directory, prefix, unique & 0xFFFF);
		return unique;
	}
	unsigned number = static_cast<unsigned>(getpid()) & 0xFFFF;
	for (int tries = 0; tries < 0x10000; ++tries, number = (number + 1) & 0xFFFF) {
		if (number == 0) {
			continue;
		}
		std::snprintf(buffer, 260, "%s/%.3s%X.tmp", directory, prefix, number);
		int const descriptor = open(buffer, O_CREAT | O_EXCL | O_WRONLY, 0644);
		if (descriptor >= 0) {
			close(descriptor);
			return number;
		}
	}
	return 0;
#endif
}

} // namespace Platform
