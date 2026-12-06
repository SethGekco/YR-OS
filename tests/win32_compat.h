#pragma once

// Not a test: the POSIX pieces tests use that mingw lacks, force-included
// into every test of the 32-bit Windows build (cmake/mingw-i686.cmake) and
// nowhere else. No <windows.h>: its macros would reach the game's headers.
#ifdef _WIN32

#define _USE_MATH_DEFINES
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <direct.h>
#include <io.h>
#include <malloc.h>
#include <sys/utime.h>

// Files open in binary mode, as on POSIX (the runtime's default is text).
#include <fcntl.h>
inline int const OpenYRBinaryMode = (_fmode = _O_BINARY, 0);

// mkdir with a mode (the mode has no meaning on Windows).
inline int mkdir(char const * path, int) { return ::_mkdir(path); }

inline int setenv(char const * name, char const * value, int overwrite)
{
	if (!overwrite && std::getenv(name) != nullptr) {
		return 0;
	}
	return ::_putenv_s(name, value);
}

inline int unsetenv(char const * name) { return ::_putenv_s(name, ""); }

// The tests' watchdog against a hang: no alarm signal on Windows (ctest's
// own timeout stands in).
#ifndef SIGALRM
#define SIGALRM 14
#endif
inline unsigned alarm(unsigned) { return 0; }

// The computer's name as GetComputerNameA answers it (Wine and Windows
// keep it in COMPUTERNAME).
inline int gethostname(char * name, std::size_t size)
{
	char const * const host = std::getenv("COMPUTERNAME");
	if (host == nullptr || size == 0) {
		return -1;
	}
	std::strncpy(name, host, size - 1);
	name[size - 1] = 0;
	return 0;
}

// Access and modification times of an open descriptor, whole seconds.
inline int futimens(int handle, struct timespec const times[2])
{
	struct _utimbuf when;
	when.actime = times[0].tv_sec;
	when.modtime = times[1].tv_sec;
	return ::_futime(handle, &when);
}

// The bytes in use on the C runtime's heap, as glibc's mallinfo2 answers
// uordblks.
struct OpenYRMallinfo
{
	std::size_t uordblks;
};
inline OpenYRMallinfo mallinfo2()
{
	_HEAPINFO entry{};
	std::size_t used = 0;
	while (::_heapwalk(&entry) == _HEAPOK) {
		if (entry._useflag == _USEDENTRY) {
			used += entry._size;
		}
	}
	return {used};
}

#endif
