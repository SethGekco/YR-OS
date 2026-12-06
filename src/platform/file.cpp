#include "platform/file.h"

#ifdef _WIN32

// The executable's own calls (0x65CB50 and its neighbours). A HANDLE is
// 32 bits here, so it travels as the int the file classes keep;
// INVALID_HANDLE_VALUE is -1.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>

namespace Platform {

namespace {

HANDLE Native(int handle)
{
	return reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(handle));
}

} // namespace

int File_Open(char const * name, FileOpenMode mode)
{
	HANDLE handle = INVALID_HANDLE_VALUE;
	switch (mode) {
	case FileOpenMode::Read: // 0x65CBA8
		handle = ::CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, nullptr);
		break;
	case FileOpenMode::Write: // 0x65CB94
		handle = ::CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		break;
	case FileOpenMode::ReadWrite: // 0x65CB80
		handle = ::CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
			nullptr);
		break;
	case FileOpenMode::Probe: // 0x65CC46
		handle = ::CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
			nullptr);
		break;
	}
	return handle == INVALID_HANDLE_VALUE ? InvalidFileHandle
		: static_cast<int>(reinterpret_cast<std::intptr_t>(handle));
}

bool File_Close(int handle)
{
	return ::CloseHandle(Native(handle)) != 0;
}

bool File_Read(int handle, void * buffer, unsigned count, unsigned & bytesRead)
{
	DWORD got = 0;
	BOOL const ok = ::ReadFile(Native(handle), buffer, count, &got, nullptr);
	bytesRead = got;
	return ok != 0;
}

bool File_Write(int handle, void const * buffer, unsigned count, unsigned & bytesWritten)
{
	DWORD put = 0;
	BOOL const ok = ::WriteFile(Native(handle), buffer, count, &put, nullptr);
	bytesWritten = put;
	return ok != 0;
}

unsigned File_Seek(int handle, int offset, int whence)
{
	return ::SetFilePointer(Native(handle), offset, nullptr, static_cast<DWORD>(whence));
}

unsigned File_Size(int handle)
{
	return ::GetFileSize(Native(handle), nullptr);
}

bool File_Delete(char const * name)
{
	return ::DeleteFileA(name) != 0;
}

unsigned File_LastError()
{
	return ::GetLastError();
}

unsigned File_Time(int handle)
{
	BY_HANDLE_FILE_INFORMATION info;
	if (!::GetFileInformationByHandle(Native(handle), &info)) {
		return 0;
	}
	WORD date = 0;
	WORD time = 0;
	if (!::FileTimeToDosDateTime(&info.ftLastWriteTime, &date, &time)) {
		return 0;
	}
	return (static_cast<unsigned>(date) << 16) | time;
}

bool File_SetTime(int handle, unsigned dosDateTime)
{
	FILETIME when;
	if (!::DosDateTimeToFileTime(static_cast<WORD>(dosDateTime >> 16), static_cast<WORD>(dosDateTime), &when)) {
		return false;
	}
	return ::SetFileTime(Native(handle), nullptr, &when, &when) != 0;
}

bool File_WriteTime(int handle, unsigned & low, unsigned & high)
{
	FILETIME when;
	if (!::GetFileTime(Native(handle), nullptr, nullptr, &when)) {
		return false;
	}
	low = when.dwLowDateTime;
	high = when.dwHighDateTime;
	return true;
}

} // namespace Platform

#else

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

#endif
