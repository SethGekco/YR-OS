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

// gamemd 0x43AE10 Buffer::operator=(Buffer const &) (?)
Buffer & Buffer::operator=(Buffer const & other)
{
	if (&other != this) {
		if (IsAllocated) { // +0x08
			::operator delete(Block); // 0x7C8B3D
		}
		IsAllocated = false;
		Block = other.Block; // +0x00
		Size = other.Size;   // +0x04
	}
	return *this;
}

// gamemd 0x43AE80 Buffer::Reset() (?)
void Buffer::Reset()
{
	if (IsAllocated) {
		::operator delete(Block);
	}
	Block = nullptr;
	Size = 0;
	IsAllocated = false;
}
