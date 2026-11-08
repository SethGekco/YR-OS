// VERIFIES 0x4DF0D0 (FootClass::AbortMotion) and VERIFIES 0x4DA1C0
// (FootClass::ClearNavigationList). Expected states worked out by hand from
// the pseudocode.
#include "foot/footclass.h"
#include "fakes.h"

#include "abstract/abstractclass.h"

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

class Foot : public FakeFoot
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

class Thing : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	Thing a;
	Thing b;
	Thing c;
	Foot foot;
	foot.unknown_5A0 = &a;
	foot.Destination = &b;
	foot.LastDestination = &c;
	foot.AbortMotion();
	Check("abort clears the destination and the word before it", foot.unknown_5A0 == nullptr && foot.Destination == nullptr);
	Check("abort keeps the last destination", foot.LastDestination == &c);

	foot.NavQueue.AddItem(&a);
	foot.NavQueue.AddItem(&b);
	Check("queue filled", foot.NavQueue.Count == 2);
	foot.ClearNavigationList();
	Check("queue cleared", foot.NavQueue.Count == 0 && foot.NavQueue.Items == nullptr && foot.NavQueue.Capacity == 0);
	foot.ClearNavigationList();
	Check("clearing again is harmless", foot.NavQueue.Count == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
