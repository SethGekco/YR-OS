#include "runtime/cachestraw.h"

#include <cstring>

// Inlined into INIClass::Load (0x525A60): Buffer(int) (0x43ADC0, called),
// Index and Length 0.
CacheStraw::CacheStraw(int size)
	: Block(size)
{
}

// gamemd 0x52AE70 CacheStraw::~CacheStraw() (?)
// Frees the block (Buffer's destructor), then unchains (Straw's); the
// members and the base do both here.
CacheStraw::~CacheStraw()
{
}

// Written from the disassembly when Ghidra made no function there; the
// pseudocode it has now (FUN_004a2780) agrees (wave 17b).
// gamemd 0x4A2780 CacheStraw::Get(void *, int) (?)
int CacheStraw::Get(void * buffer, int length)
{
	int total = 0;
	if (Block.Block == nullptr || buffer == nullptr || length <= 0) {
		return 0;
	}
	char * out = static_cast<char *>(buffer);
	for (;;) {
		if (Length > 0) {
			int const count = Length < length ? Length : length;
			std::memmove(out, static_cast<char const *>(Block.Block) + Index, static_cast<std::size_t>(count));
			Index += count;
			total += count;
			Length -= count;
			length -= count;
			out += count;
		}
		if (length == 0) {
			break;
		}
		// Refill from the source (Straw::Get forwards to ChainTo); an empty
		// answer ends the read short.
		Length = Straw::Get(Block.Block, Block.Size);
		Index = 0;
		if (Length == 0 || length <= 0) {
			break;
		}
	}
	return total;
}
