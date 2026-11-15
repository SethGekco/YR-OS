// VERIFIES 0x4A2780
// CacheStraw::Get (wave 17b, lower range: the marker added to the body
// written from the disassembly before Ghidra had the function), through a
// source that hands out at most three bytes per call. Expected values by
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

class TextStraw : public Straw
{
public:
	explicit TextStraw(std::string text) : Text(std::move(text)) {}
	int Get(void * buffer, int length) override
	{
		++Calls;
		int const left = static_cast<int>(Text.size()) - Position;
		int count = length < 3 ? length : 3;
		if (count > left) {
			count = left;
		}
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
	int Calls = 0;
};

} // namespace

int main()
{
	TextStraw source("abcdefg");
	CacheStraw cache(4);
	cache.Get_From(&source);
	char out[16] = {};

	// No buffer, no length: 0, nothing asked of the source.
	Check("no buffer", cache.Get(nullptr, 4) == 0 && source.Calls == 0);
	Check("no length", cache.Get(out, 0) == 0 && cache.Get(out, -1) == 0 && source.Calls == 0);

	// Five bytes: a block of three (the source's most), then three more of
	// which two are handed out; one stays for the next call.
	Check("five across two blocks", cache.Get(out, 5) == 5 && std::memcmp(out, "abcde", 5) == 0 && source.Calls == 2
		&& cache.Index == 2 && cache.Length == 1);
	// Ten more: the one left, then "g", then the source is dry: 2 bytes.
	std::memset(out, 0, sizeof(out));
	Check("short at the end", cache.Get(out, 10) == 2 && std::memcmp(out, "fg", 2) == 0 && source.Calls == 4
		&& cache.Length == 0 && cache.Index == 0);
	// Dry: one more call to the source, nothing.
	Check("dry", cache.Get(out, 1) == 0 && source.Calls == 5);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
