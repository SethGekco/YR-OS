// RefCounted's own slots (wave 17b, upper range): the destructor and
// Release, which deletes the object when its last reference goes.
// Expected values by hand from the disassembly.
// VERIFIES 0x65D660
// VERIFIES 0x65D670
#include "runtime/refcountptr.h"

#include <cstdio>

namespace {

int failures = 0;
int destroyed = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class Thing final : public RefCounted
{
public:
	~Thing() override { ++destroyed; }
	void Unknown_04() override {}
};

} // namespace

int main()
{
	// Two pointers hold it: the first let go leaves it, the second deletes
	// it (through the virtual destructor, the base's last).
	Thing * const thing = new Thing;
	{
		RefCountPtr first;
		RefCountPtr second;
		first.Assign(thing);
		second.Assign(thing);
		Check("two references", thing->RefCount == 2);
		first.Assign(nullptr);
		Check("one let go: kept", thing->RefCount == 1 && destroyed == 0);
	}
	Check("the last let go: deleted", destroyed == 1);

	// Release itself: down by one, deleted at 0.
	Thing * const other = new Thing;
	other->RefCount = 2;
	other->Release();
	Check("release: down to 1", other->RefCount == 1 && destroyed == 1);
	RefCounted * const base = other;
	base->Release();
	Check("release: deleted at 0", destroyed == 2);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17u_refcounted: all passed\n");
	return 0;
}
