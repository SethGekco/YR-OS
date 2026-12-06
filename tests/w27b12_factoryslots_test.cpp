// Two slots of FactoryClass (vtable 0x7E88D0; wave 27, batch b12), called
// by their qualified names. Expected values by hand from the disassembly:
// - 0x4CA580, PointerExpired (slot 10): the word at +0x58 (Object) set to 0
//   when it equals the pointer given; nothing else read or written (the
//   flag is not read; no base call).
// - 0x4CA750, WhatAmI (slot 11): 0xC (AbstractType::Factory).
#include "factory/factoryclass.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"

#include <cstdint>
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

// VERIFIES 0x4CA580
void TestPointerExpired()
{
	static BuildingTypeClass type{}; // global type objects are never deleted
	FakeTechno product;
	FakeTechno other;
	// A made-up owner, never followed.
	HouseClass * const owner = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x5000));
	FactoryClass factory;
	factory.Object = &product;
	factory.Owner = owner;
	factory.Balance = 77;
	factory.SpecialItem = 3;
	factory.QueuedObjects.AddItem(&type);

	factory.FactoryClass::PointerExpired(&other, true);
	Check("another object, removed: the product kept", factory.Object == &product);
	factory.FactoryClass::PointerExpired(nullptr, false);
	Check("null: the product kept", factory.Object == &product);
	factory.FactoryClass::PointerExpired(reinterpret_cast<AbstractClass *>(owner), true);
	Check("the owner: nothing (only Object is compared)", factory.Owner == owner && factory.Object == &product);
	factory.FactoryClass::PointerExpired(&type, true);
	Check("a queued type: the queue kept", factory.QueuedObjects.Count == 1 && factory.QueuedObjects.Items[0] == &type);
	factory.FactoryClass::PointerExpired(&product, false);
	Check("the product, not removed: forgotten all the same", factory.Object == nullptr);
	Check("the rest untouched", factory.Owner == owner && factory.Balance == 77 && factory.SpecialItem == 3
		&& factory.QueuedObjects.Count == 1);
	factory.Object = &product;
	AbstractClass * const asAbstract = &factory;
	asAbstract->PointerExpired(&product, true);
	Check("the product, removed, through the vtable: forgotten", factory.Object == nullptr);
	// Null Object and a null pointer: equal, set to 0 again.
	factory.FactoryClass::PointerExpired(nullptr, true);
	Check("null against null: stays null", factory.Object == nullptr);
	factory.QueuedObjects.Clear();
}

// VERIFIES 0x4CA750
void TestWhatAmI()
{
	FactoryClass factory;
	Check("WhatAmI: 0xC", static_cast<int>(factory.FactoryClass::WhatAmI()) == 0xC
		&& factory.FactoryClass::WhatAmI() == AbstractType::Factory);
	AbstractClass const * const asAbstract = &factory;
	Check("WhatAmI: through the vtable", static_cast<int>(asAbstract->WhatAmI()) == 0xC);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestPointerExpired();
	TestWhatAmI();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
