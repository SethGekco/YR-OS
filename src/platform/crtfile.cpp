// The C runtime file-descriptor shim (platform/crtfile.h): the Windows C
// runtime's own calls there, POSIX on the host.

#include "platform/crtfile.h"

#include <cstdio>

#ifdef _WIN32
#include <io.h>
#include <wchar.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef _WIN32

int Platform::Crt_Open(char const * name, int flags)
{
	if (name == nullptr) {
		return -1;
	}
	// The executable's flags as they are (_O_BINARY | _O_RDONLY): no text
	// translation.
	return ::_open(name, flags); // 0x7D5433
}

int Platform::Crt_Close(int fd)
{
	return ::_close(fd); // 0x7D2A74
}

int Platform::Crt_Read(int fd, void * buffer, unsigned count)
{
	return ::_read(fd, buffer, count); // 0x7D07DF
}

long Platform::Crt_Lseek(int fd, long offset, int whence)
{
	return ::_lseek(fd, offset, whence); // 0x7D7638
}

long Platform::Crt_FileLength(int fd)
{
	return ::_filelength(fd); // 0x7DDF78
}

#else

int Platform::Crt_Open(char const * name, int)
{
	if (name == nullptr) {
		return -1;
	}
	int fd;
	do {
		fd = ::open(name, O_RDONLY);
	} while (fd < 0 && errno == EINTR);
	return fd < 0 ? -1 : fd;
}

int Platform::Crt_Close(int fd)
{
	return ::close(fd) == 0 ? 0 : -1;
}

int Platform::Crt_Read(int fd, void * buffer, unsigned count)
{
	// The runtime's _read returns what one read gave; a read cut short by a
	// signal is retried here, the rest of a short read is not.
	ssize_t got;
	do {
		got = ::read(fd, buffer, count);
	} while (got < 0 && errno == EINTR);
	return got < 0 ? -1 : static_cast<int>(got);
}

long Platform::Crt_Lseek(int fd, long offset, int whence)
{
	off_t const place = ::lseek(fd, static_cast<off_t>(offset), whence);
	return place < 0 ? -1L : static_cast<long>(place);
}

long Platform::Crt_FileLength(int fd)
{
	struct stat status;
	if (::fstat(fd, &status) != 0) {
		return -1L;
	}
	return static_cast<long>(status.st_size);
}

#endif

namespace Platform {

int (*PutWideLineHandler)(char16_t const * text) = nullptr;

int Crt_Put_Wide_Line(char16_t const * text)
{
	if (PutWideLineHandler != nullptr) {
		return PutWideLineHandler(text);
	}
#ifdef _WIN32
	// A wchar_t is 16 bits there, as the executable's.
	static_assert(sizeof(wchar_t) == sizeof(char16_t));
	return ::_putws(reinterpret_cast<wchar_t const *>(text)); // 0x7CB12E
#else
	for (; text != nullptr && *text != 0; ++text) {
		int const c = *text <= 0xFF ? static_cast<int>(*text) : '?';
		if (std::fputc(c, stdout) == EOF) {
			return -1;
		}
	}
	return std::fputc('\n', stdout) == EOF ? -1 : 0;
#endif
}

} // namespace Platform
