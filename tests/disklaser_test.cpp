// VERIFIES 0x4A7A30 (DiskLaserClass::DiskLaserClass) and VERIFIES 0x4A7900
// (PointerGotInvalid). Expected states worked out by hand from the
// pseudocode.
#include "trigger/destroyedobjects.h"
#include "disklaser/disklaserclass.h"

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

class Thing : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	DiskLaserClass * laser = new DiskLaserClass;
	Check("constructor: nothing set", laser->Owner == nullptr && laser->Target == nullptr && laser->Weapon == nullptr
		&& laser->Progress == 0 && laser->Facing == 0 && laser->unknown_38 == 0 && laser->Damage == 0);
	Check("constructor: in Array", DiskLaserClass::Array.Count == 1 && DiskLaserClass::Array.Items[0] == laser);

	Thing owner;
	Thing target;
	Thing other;
	laser->Owner = reinterpret_cast<TechnoClass *>(&owner);
	laser->Target = reinterpret_cast<TechnoClass *>(&target);
	laser->Progress = 5;
	laser->PointerGotInvalid(&other);
	Check("an unrelated object changes nothing", laser->Progress == 5 && DestroyedObjects.Count == 0);
	laser->PointerGotInvalid(&owner);
	Check("the firer expiring marks the laser done", laser->Progress == -1 && DestroyedObjects.Count == 1
		&& DestroyedObjects.Items[0] == laser);
	laser->Progress = 5;
	laser->PointerGotInvalid(&target);
	Check("the target expiring too (listed again)", laser->Progress == -1 && DestroyedObjects.Count == 2);
	laser->Target = laser->Owner;
	laser->PointerGotInvalid(&owner);
	Check("an object that is both is listed twice more", DestroyedObjects.Count == 4);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
