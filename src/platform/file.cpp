#include "platform/file.h"

#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Platform {

int File_Open(char const * name, FileOpenMode mode)
{
	int flags = O_RDONLY;
	switch (mode) {
	case FileOpenMode::Read:
	case FileOpenMode::Probe:
		flags = O_RDONLY;
		break;
	case FileOpenMode::Write:
		flags = O_WRONLY | O_CREAT | O_TRUNC;
		break;
	case FileOpenMode::ReadWrite:
		flags = O_RDWR | O_CREAT;
		break;
	}
	int const handle = ::open(name, flags, 0666);
	return handle < 0 ? InvalidFileHandle : handle;
}

bool File_Close(int handle)
{
	return ::close(handle) == 0;
}

bool File_Read(int handle, void * buffer, unsigned count, unsigned & bytesRead)
{
	bytesRead = 0;
	for (;;) {
		ssize_t const got = ::read(handle, buffer, count);
		if (got >= 0) {
			bytesRead = static_cast<unsigned>(got);
			return true;
		}
		if (errno != EINTR) {
			return false;
		}
	}
}

bool File_Write(int handle, void const * buffer, unsigned count, unsigned & bytesWritten)
{
	bytesWritten = 0;
	char const * cursor = static_cast<char const *>(buffer);
	while (bytesWritten < count) {
		ssize_t const put = ::write(handle, cursor + bytesWritten, count - bytesWritten);
		if (put < 0) {
			if (errno == EINTR) {
				continue;
			}
			return false;
		}
		if (put == 0) {
			errno = ENOSPC;
			return false;
		}
		bytesWritten += static_cast<unsigned>(put);
	}
	return true;
}

unsigned File_Seek(int handle, int offset, int whence)
{
	off_t const position = ::lseek(handle, offset, whence);
	if (position < 0) {
		return 0xFFFFFFFFu;
	}
	return static_cast<unsigned>(position);
}

unsigned File_Size(int handle)
{
	struct stat info;
	if (::fstat(handle, &info) != 0) {
		return 0xFFFFFFFFu;
	}
	return static_cast<unsigned>(info.st_size);
}

bool File_Delete(char const * name)
{
	return ::unlink(name) == 0;
}

unsigned File_LastError()
{
	return static_cast<unsigned>(errno);
}

unsigned File_Time(int handle)
{
	struct stat info;
	if (::fstat(handle, &info) != 0) {
		return 0;
	}
	// FileTimeToDosDateTime packs the calendar fields of the time as given
	// (UTC from GetFileInformationByHandle) with two-second resolution and
	// years from 1980.
	std::time_t const when = info.st_mtime;
	struct tm parts;
	if (::gmtime_r(&when, &parts) == nullptr) {
		return 0;
	}
	unsigned const date = (static_cast<unsigned>(parts.tm_year + 1900 - 1980) << 9)
		| (static_cast<unsigned>(parts.tm_mon + 1) << 5)
		| static_cast<unsigned>(parts.tm_mday);
	unsigned const time = (static_cast<unsigned>(parts.tm_hour) << 11)
		| (static_cast<unsigned>(parts.tm_min) << 5)
		| (static_cast<unsigned>(parts.tm_sec) >> 1);
	return ((date & 0xFFFFu) << 16) | (time & 0xFFFFu);
}

bool File_SetTime(int handle, unsigned dosDateTime)
{
	struct stat info;
	if (::fstat(handle, &info) != 0) {
		return false;
	}
	unsigned const date = dosDateTime >> 16;
	unsigned const time = dosDateTime & 0xFFFFu;
	struct tm parts = {};
	parts.tm_year = static_cast<int>((date >> 9) & 0x7F) + 1980 - 1900;
	parts.tm_mon = static_cast<int>((date >> 5) & 0x0F) - 1;
	parts.tm_mday = static_cast<int>(date & 0x1F);
	parts.tm_hour = static_cast<int>((time >> 11) & 0x1F);
	parts.tm_min = static_cast<int>((time >> 5) & 0x3F);
	parts.tm_sec = static_cast<int>(time & 0x1F) * 2;
	// DosDateTimeToFileTime rejects a field out of its calendar range.
	if (parts.tm_mon < 0 || parts.tm_mon > 11 || parts.tm_mday < 1 || parts.tm_mday > 31
	    || parts.tm_hour > 23 || parts.tm_min > 59 || parts.tm_sec > 59) {
		return false;
	}
	std::time_t const when = ::timegm(&parts);
	if (when == static_cast<std::time_t>(-1)) {
		return false;
	}
	struct timespec times[2];
	times[0].tv_sec = when;
	times[0].tv_nsec = 0;
	times[1] = times[0];
	return ::futimens(handle, times) == 0;
}

bool File_WriteTime(int handle, unsigned & low, unsigned & high)
{
	struct stat info;
	if (::fstat(handle, &info) != 0) {
		return false;
	}
	// 11,644,473,600 seconds from 1601 to 1970, in 100-nanosecond steps.
	unsigned long long const steps = (static_cast<unsigned long long>(info.st_mtim.tv_sec) + 11644473600ull) * 10000000ull
		+ static_cast<unsigned long long>(info.st_mtim.tv_nsec) / 100u;
	low = static_cast<unsigned>(steps);
	high = static_cast<unsigned>(steps >> 32);
	return true;
}

} // namespace Platform
