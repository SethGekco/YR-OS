#include "runtime/bufferpipe.h"

#include <cstring>

BufferPipe::BufferPipe(void * block, int size) :
	Buffer(block, size)
{
}

// gamemd 0x4AECA0 BufferPipe::~BufferPipe() (deleting)
BufferPipe::~BufferPipe()
{
	// The Buffer is destroyed first (0x43AE50), then the Pipe (0x631C80).
}

// gamemd 0x7BA3C0 BufferPipe::Put(void const *, int)
int BufferPipe::Put(void const * source, int length)
{
	if (Buffer.Block == nullptr || source == nullptr || length < 1) {
		return 0;
	}
	int count = length;
	if (Buffer.Size != 0) {
		int const room = Buffer.Size - Index;
		if (length >= room) {
			count = room;
		}
	}
	if (count > 0) {
		std::memmove(static_cast<char *>(Buffer.Block) + Index, source, static_cast<std::size_t>(count)); // 0x7CA090
	}
	Index += count;
	return count;
}
