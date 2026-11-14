// The C runtime file-descriptor shim (platform/crtfile.h) over POSIX.

#include "platform/crtfile.h"

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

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
