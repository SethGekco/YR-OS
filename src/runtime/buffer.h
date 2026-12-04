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

	// (?) No block, size 0, not owned. No caller in the executable.
	Buffer();

	// (?) `other`'s block and size, not owned. No caller in the executable.
	Buffer(Buffer const & other);

	// (?) What the executable's third (block, size) constructor does: the
	// size kept; `block` taken as given (not owned) when there is one,
	// else `size` bytes allocated and owned whatever the size (the size
	// test of Buffer(void *, int) is missing). No caller in the executable.
	void ConstructAlways(void * block, int size);

	// (?) What the executable's second size constructor does: `size` bytes
	// allocated and owned whatever the size. No caller in the executable.
	void ConstructAllocated(int size);

	// (?) The block freed when it is the object's own; nothing cleared.
	// No caller in the executable.
	void FreeBlock();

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

namespace Game {

// (?) A buffer pointer nothing in the executable sets: Game::FreeGameData
// destroys (0x43AE50) and frees it when not null, and clears it. Null
// always; named by behavior. Declared here rather than in game/globals.h:
// a global Buffer there would clash with SessionIpb::Buffer where that
// namespace is used whole.
extern Buffer * UnusedBuffer; // 0xA83DB8

} // namespace Game
