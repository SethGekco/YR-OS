#include "runtime/buffer.h"

#include <new>

// gamemd 0x43AD00 Buffer::Buffer(void *, int) (?)
Buffer::Buffer(void * block, int size)
	: Block(block)
	, Size(size)
	, IsAllocated(false)
{
	if (block == nullptr && size > 0) {
		// Raw bytes from the game's allocator; a null result is kept and
		// still marked as owned, as in the original.
		Block = ::operator new(static_cast<unsigned>(size), std::nothrow);
		IsAllocated = true;
	}
}

// gamemd 0x43ADC0 Buffer::Buffer(int) (?)
Buffer::Buffer(int size)
	: Block(nullptr)
	, Size(size)
	, IsAllocated(false)
{
	if (size > 0) {
		// The game's allocator (0x7C8E17); a null result is kept and still
		// marked as owned, as in the original.
		Block = ::operator new(static_cast<unsigned>(size), std::nothrow);
		IsAllocated = true;
	}
}

// gamemd 0x43AE50 Buffer::~Buffer() (?)
Buffer::~Buffer()
{
	if (IsAllocated) {
		::operator delete(Block);
	}
	Block = nullptr;
	Size = 0;
	IsAllocated = false;
}
