// VERIFIES 0x52AE70 (CacheStraw::~CacheStraw). CacheStraw::Get (0x4A2780,
// no ledger entry: Ghidra made no function there) is exercised through a
// source that hands out a few bytes per call. Expected bytes worked out by
// hand from the disassembly.
#include "runtime/cachestraw.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A straw over a string that gives at most `Chunk` bytes per Get and
// counts the calls.
class TextStraw : public Straw
{
public:
	TextStraw(std::string text, int chunk) : Text(std::move(text)), Chunk(chunk) {}
	int Get(void * buffer, int length) override
	{
		++Calls;
		int const left = static_cast<int>(Text.size()) - Position;
		int count = length < Chunk ? length : Chunk;
		if (count > left) {
			count = left;
		}
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Chunk;
	int Position = 0;
	int Calls = 0;
};

} // namespace

int main()
{
	// A 4-byte block over a 3-bytes-per-call source.
	TextStraw source("abcdefghij", 3);
	{
		CacheStraw cache(4);
		Check("block allocated", cache.Block.Block != nullptr && cache.Block.Size == 4 && cache.Block.IsAllocated);
		cache.Get_From(&source);
		Check("chained", cache.ChainTo == &source && source.ChainFrom == &cache);

		char out[16] = {};
		Check("one byte", cache.Get(out, 1) == 1 && out[0] == 'a');
		Check("one read filled the block with 3", cache.Length == 2 && cache.Index == 1 && source.Calls == 1);
		Check("rest of block then refill", cache.Get(out, 4) == 4 && std::memcmp(out, "bcde", 4) == 0);
		Check("refilled once", source.Calls == 2 && cache.Length == 1 && cache.Index == 2);
		Check("zero length", cache.Get(out, 0) == 0);
		Check("null buffer", cache.Get(nullptr, 3) == 0);
		// Five more wanted, four left: a short read.
		Check("short read at the end", cache.Get(out, 6) == 5 && std::memcmp(out, "fghij", 5) == 0);
		Check("exhausted", cache.Get(out, 1) == 0);
		// The destructor unchains and frees the block.
	}
	Check("destructor unchained", source.ChainFrom == nullptr);

	// No block: nothing is read.
	CacheStraw empty(0);
	TextStraw other("xyz", 3);
	empty.Get_From(&other);
	char out[4] = {};
	Check("no block, no bytes", empty.Get(out, 3) == 0 && other.Calls == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
