#include "runtime/bufferstraw.h"

#include <cstddef>
#include <cstring>

// gamemd 0x4AEC30 BufferStraw::~BufferStraw() (?)
BufferStraw::~BufferStraw()
{
}

// gamemd 0x7BA4D0 BufferStraw::Get(void*, int) (?)
int BufferStraw::Get(void * buffer, int length)
{
	if (Block.Block == nullptr || buffer == nullptr || length <= 0) {
		return 0;
	}
	int count = length;
	if (Block.Size != 0) {
		int const left = Block.Size - Index;
		if (length >= left) {
			count = left;
		}
	}
	if (count > 0) {
		std::memmove(buffer, static_cast<unsigned char const *>(Block.Block) + Index,
			static_cast<std::size_t>(count)); // 0x7CA090
	}
	Index += count;
	return count;
}
