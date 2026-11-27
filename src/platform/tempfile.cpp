// Platform shim, not a conversion: platform/tempfile.h.

#include "platform/tempfile.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace Platform {

unsigned (*WindowsDirectoryHandler)(char * buffer, unsigned size) = nullptr;
unsigned (*TempFileNameHandler)(char const * directory, char const * prefix, unsigned unique, char * buffer) = nullptr;

unsigned Windows_Directory(char * buffer, unsigned size)
{
	if (WindowsDirectoryHandler != nullptr) {
		return WindowsDirectoryHandler(buffer, size);
	}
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
}

unsigned Temp_File_Name(char const * directory, char const * prefix, unsigned unique, char * buffer)
{
	if (TempFileNameHandler != nullptr) {
		return TempFileNameHandler(directory, prefix, unique, buffer);
	}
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
}

} // namespace Platform
