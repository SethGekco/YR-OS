// VERIFIES 0x43AD00 (Buffer::Buffer) and VERIFIES 0x43AE50 (Buffer::~Buffer).
// Expected states worked out by hand from the pseudocode.
#include "runtime/buffer.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	{
		Buffer owned(nullptr, 16);
		Check("null block and a size: allocated", owned.Block != nullptr && owned.Size == 16 && owned.IsAllocated);
		char external[8];
		Buffer given(external, 8);
		Check("a given block is kept", given.Block == external && given.Size == 8 && !given.IsAllocated);
		Buffer empty(nullptr, 0);
		Check("size 0: nothing", empty.Block == nullptr && empty.Size == 0 && !empty.IsAllocated);
		Buffer negative(nullptr, -5);
		Check("negative size: nothing, size kept", negative.Block == nullptr && negative.Size == -5 && !negative.IsAllocated);
	}
	{
		// The destructor leaves the fields cleared; running it again on the
		// cleared object (as the scope's end will) frees nothing.
		Buffer owned(nullptr, 4);
		owned.~Buffer();
		Check("destructor clears", owned.Block == nullptr && owned.Size == 0 && !owned.IsAllocated);
		char external[4];
		Buffer given(external, 4);
		given.~Buffer();
		Check("destructor forgets a given block", given.Block == nullptr && given.Size == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
