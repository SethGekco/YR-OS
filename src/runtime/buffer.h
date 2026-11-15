#pragma once

// A block of memory that may be the object's own (?). Ghidra's FUN_0043AD00,
// FUN_0043ADC0 and FUN_0043AE50; named by behavior. The game passes one to
// every reader that fills a caller's buffer or allocates its own.
class Buffer
{
public:
	// Takes `block` as given, or allocates `size` bytes when `block` is
	// null and `size` positive.
	Buffer(void * block, int size);

	// (?) A block of `size` bytes of its own (allocated when `size` is
	// positive; otherwise none, not owned). Named by behavior.
	explicit Buffer(int size);

	// Frees the block when it is the object's own.
	~Buffer();

	// (?) Takes `other`'s block and size without owning them (its own
	// block, if any, freed first); nothing when `other` is the object
	// itself. Named by behavior.
	Buffer & operator=(Buffer const & other);

	// (?) The destructor's body without leaving: the block freed when it is
	// the object's own, then no block, size 0, not owned. Named by behavior.
	void Reset();

	void * Block;      // +0x00
	int Size;          // +0x04
	bool IsAllocated;  // +0x08
};
