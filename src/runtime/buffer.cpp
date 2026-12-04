#include "runtime/buffer.h"

#include <new>

// gamemd 0x43AD00 Buffer::Buffer(void *, int) (?)
// gamemd 0x43AD40 Buffer::Buffer(void *, int) (?)
// gamemd 0x43AD80 Buffer::Buffer(void *, int) (?)
// (0x43AD40 and 0x43AD80, which no caller reaches, are the same
// instructions.)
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

// gamemd 0x43ADF0 Buffer::Buffer(Buffer const &) (?)
Buffer::Buffer(Buffer const & other)
	: Block(other.Block)  // +0x00
	, Size(other.Size)    // +0x04
	, IsAllocated(false)  // +0x08
{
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

// gamemd 0x43AEB0 Buffer::Buffer(void *, int) (?)
void Buffer::ConstructAlways(void * block, int size)
{
	Size = size; // +0x04
	if (block != nullptr) {
		Block = block; // +0x00
		IsAllocated = false;
		return;
	}
	// The game's allocator (0x7C8E17) for any size; a null result is kept
	// and still marked as owned.
	Block = ::operator new(static_cast<unsigned>(size), std::nothrow);
	IsAllocated = true; // +0x08
}

// gamemd 0x43AEF0 Buffer::Buffer(int) (?)
void Buffer::ConstructAllocated(int size)
{
	Size = size; // +0x04
	Block = ::operator new(static_cast<unsigned>(size), std::nothrow); // 0x7C8E17
	IsAllocated = true; // +0x08
}

// gamemd 0x43AF10 Buffer::Buffer() (?)
Buffer::Buffer()
	: Block(nullptr)
	, Size(0)
	, IsAllocated(false)
{
}

// gamemd 0x43AF20 Buffer::FreeBlock() (?)
void Buffer::FreeBlock()
{
	if (IsAllocated) { // +0x08
		::operator delete(Block); // 0x7C8B3D
	}
}
