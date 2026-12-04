// The country's destructor (HouseTypeClass::~HouseTypeClass, 0x512760),
// wave 15b, middle range: a country announces itself gone (a listener of
// the types hears it, as removed) and leaves Array, the ones after it
// moving down; a country not in the list leaves the list alone. Rules
// lent: AbstractClass::AnnounceExpiredPointer tells them of a type.
// Expected values by hand from the disassembly.
#include "fakes.h"

#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "scenario/scenarioclass.h"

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

// Hears of every type that goes.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidType.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Last = object;
		LastRemoved = removed;
	}
	int Heard = 0;
	AbstractClass * Last = nullptr;
	bool LastRemoved = false;
};

void TestDestructor()
{
	LentRules rules;
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const before = HouseTypeClass::Array.Count;
	{
		Listener listener;
		HouseTypeClass * const first = new HouseTypeClass("W15MONE");
		HouseTypeClass * const middle = new HouseTypeClass("W15MTWO");
		HouseTypeClass * const last = new HouseTypeClass("W15MTHREE");
		last->VeteranUnits.AddItem(nullptr); // a list with storage of its own goes too
		Check("made: three listed", HouseTypeClass::Array.Count == before + 3);

		delete middle; // slot 8, flag 1
		Check("gone: announced once, as removed", listener.Heard == 1 && listener.Last == middle
			&& listener.LastRemoved);
		Check("gone: out of Array, the last moved down", HouseTypeClass::Array.Count == before + 2
			&& HouseTypeClass::Array.Items[before] == first && HouseTypeClass::Array.Items[before + 1] == last);
		// The indices the countries took are not renumbered.
		Check("gone: the indices kept", last->ArrayIndex == before + 2);

		// One not in the list (default-built): announced, the list kept.
		{
			HouseTypeClass loose;
		}
		Check("loose: announced, the list kept", listener.Heard == 2 && HouseTypeClass::Array.Count == before + 2);

		delete last;
		delete first;
		Check("all gone", listener.Heard == 4 && HouseTypeClass::Array.Count == before);
	}
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	// VERIFIES 0x512760
	// VERIFIES 0x5116A0 (the non-deleting copy of the same body)
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
