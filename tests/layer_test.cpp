// VERIFIES 0x551A30 (LayerClass::Sort). The sort keys come from
// ObjectClass::GetYSort on the objects' Location; expected orders worked
// out by hand (one bubble pass).
#include "layer/layerclass.h"
#include "fakes.h"

#include "object/objectclass.h"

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

class Thing : public FakeObject
{
public:
	Thing(int x, int y) { Location = CoordStruct{x, y, 0}; }
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

} // namespace

int main()
{
	Thing a(10, 20); // key 30
	Thing b(5, 5);   // key 10
	Thing c(15, 5);  // key 20

	LayerClass layer;
	layer.AddItem(&a);
	layer.AddItem(&b);
	layer.AddItem(&c);
	Check("three items", layer.Count == 3);

	// 30 10 20: the first pass swaps twice and sorts it.
	layer.Sort();
	Check("one pass sorts a nearly sorted layer", layer.Items[0] == &b && layer.Items[1] == &c && layer.Items[2] == &a);

	// 20 30 10: one pass only moves the 10 up by one place.
	layer.Items[0] = &c;
	layer.Items[1] = &a;
	layer.Items[2] = &b;
	layer.Sort();
	Check("one pass moves an item one place", layer.Items[0] == &c && layer.Items[1] == &b && layer.Items[2] == &a);
	layer.Sort();
	Check("a second pass finishes", layer.Items[0] == &b && layer.Items[1] == &c && layer.Items[2] == &a);

	// Equal keys are left in place; a single item or none does nothing.
	Thing d(20, 10); // key 30 as well
	layer.Items[2] = &d;
	layer.Items[1] = &a;
	layer.Sort();
	Check("equal keys keep their order", layer.Items[1] == &a && layer.Items[2] == &d);
	layer.Count = 1;
	layer.Sort();
	layer.Count = 0;
	layer.Sort();
	Check("short layers untouched", layer.Items[0] == &b);
	layer.Count = 3;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
