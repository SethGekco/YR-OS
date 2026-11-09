// VERIFIES 0x40B9A0 (VectorClass<T>::SetCapacity), VERIFIES 0x40BA50
// (VectorClass<T>::Clear) and VERIFIES 0x65AE60 (RadioClass::SetLinkCount).
// Expected states worked out by hand from the pseudocode.
#include "fakes.h"

#include "runtime/vectorclass.h"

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
	// VectorClass::SetCapacity on its own.
	VectorClass<int> v;
	Check("fresh", v.Items == nullptr && v.Capacity == 0 && !v.IsAllocated);
	Check("grow", v.SetCapacity(3) && v.Items != nullptr && v.Capacity == 3 && v.IsAllocated && v.IsInitialized);
	v.Items[0] = 1;
	v.Items[1] = 2;
	v.Items[2] = 3;
	Check("grow keeps the items", v.SetCapacity(5) && v.Capacity == 5 && v.Items[0] == 1 && v.Items[1] == 2 && v.Items[2] == 3);
	Check("shrink keeps what fits", v.SetCapacity(2) && v.Capacity == 2 && v.Items[0] == 1 && v.Items[1] == 2);
	int buffer[4] = {9, 9, 9, 9};
	Check("a caller's block", v.SetCapacity(4, buffer) && v.Items == buffer && !v.IsAllocated && buffer[0] == 1 && buffer[1] == 2
		&& buffer[2] == 9);
	Check("zero clears", v.SetCapacity(0) && v.Capacity == 0 && !v.IsAllocated);
	Check("quirk: the caller's block stays pointed at", v.Items == buffer);
	// Capacity is 0 now, so nothing of the caller's block is copied over.
	Check("grow from the caller's block", v.SetCapacity(2) && v.IsAllocated && v.Items != buffer && v.Capacity == 2);
	v.Clear();
	Check("Clear frees", v.Items == nullptr && v.Capacity == 0 && !v.IsAllocated);

	// SetLinkCount.
	FakeRadio radio;
	// A fresh RadioClass has one empty slot of its own (the constructor,
	// pinned in technoctor_test.cpp).
	Check("no links", radio.RadioLinks.Capacity == 1 && !radio.HasAnyLink());
	radio.SetLinkCount(3);
	Check("three empty slots", radio.RadioLinks.Capacity == 3 && radio.RadioLinks.Items[0] == nullptr
		&& radio.RadioLinks.Items[1] == nullptr && radio.RadioLinks.Items[2] == nullptr && !radio.HasAnyLink());
	FakeTechno techno;
	radio.RadioLinks.Items[0] = &techno;
	radio.SetLinkCount(2);
	Check("a smaller count changes nothing", radio.RadioLinks.Capacity == 3 && radio.RadioLinks.Items[0] == &techno);
	radio.SetLinkCount(5);
	Check("growing keeps the links and empties the new slots", radio.RadioLinks.Capacity == 5 && radio.RadioLinks.Items[0] == &techno
		&& radio.RadioLinks.Items[3] == nullptr && radio.RadioLinks.Items[4] == nullptr && radio.HasAnyLink()
		&& radio.FindLinkIndex(&techno) == 0 && radio.HasFreeLink());
	radio.RadioLinks.Clear();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
