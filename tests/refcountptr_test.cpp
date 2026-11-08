// VERIFIES 0x65D430
// VERIFIES 0x65D460
// VERIFIES 0x65D480
// VERIFIES 0x65D430, 0x65D460, 0x65D480 (RefCountPtr). Expected counts
// worked out by hand from the pseudocode.
#include "runtime/refcountptr.h"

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

class Counted : public RefCounted
{
public:
	void Unknown_04() override {}
	void Release() override { --RefCount; ++Releases; }
	int Releases = 0;
};

} // namespace

int main()
{
	Counted a;
	Counted b;
	{
		RefCountPtr p;
		Check("starts null", p.Pointer == nullptr);
		p.Assign(&a);
		Check("assign stores", p.Pointer == &a);
		Check("assign takes a reference", a.RefCount == 1 && a.Releases == 0);
		p.Assign(&a);
		Check("assign same is a no-op", a.RefCount == 1 && a.Releases == 0);
		p.Assign(&b);
		Check("assign other releases old", a.RefCount == 0 && a.Releases == 1);
		Check("assign other references new", b.RefCount == 1 && p.Pointer == &b);
		p.Assign(nullptr);
		Check("assign null releases", b.RefCount == 0 && b.Releases == 1 && p.Pointer == nullptr);
		p.Assign(nullptr);
		Check("assign null twice is a no-op", b.Releases == 1);
		p.Assign(&a);
	}
	Check("destructor releases", a.RefCount == 0 && a.Releases == 2);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
