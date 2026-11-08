// VERIFIES 0x473430 (PassengersClass::RemoveFirstPassenger),
// VERIFIES 0x4734B0 (RemovePassenger) and VERIFIES 0x473500 (IndexOf). Expected
// states worked out by hand from the pseudocode and the disassembly of
// IndexOf's loop.
#include "techno/passengersclass.h"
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

class Foot : public FakeFoot
{
public:
	Foot() { AbstractFlags = static_cast<unsigned char>(AbstractFlag::Foot) | static_cast<unsigned char>(AbstractFlag::Object); }
	AbstractType WhatAmI() const override { return AbstractType::Infantry; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

} // namespace

int main()
{
	Foot p1;
	Foot p2;
	Foot p3;
	Foot outsider;
	p1.NextObject = &p2;
	p2.NextObject = &p3;
	PassengersClass passengers;
	passengers.NumPassengers = 3;
	passengers.FirstPassenger = &p1;

	Check("index of the first", passengers.IndexOf(&p1) == 1);
	Check("index of the second", passengers.IndexOf(&p2) == 2);
	Check("index of the third", passengers.IndexOf(&p3) == 3);
	Check("outsider: 0 (the original hangs here)", passengers.IndexOf(&outsider) == 0);
	p2.AbstractFlags = 0;
	Check("a non-foot in the chain ends the search", passengers.IndexOf(&p3) == 0 && passengers.IndexOf(&p2) == 0);
	p2.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Foot);
	PassengersClass none;
	Check("empty: 0", none.IndexOf(&p1) == 0);

	passengers.RemovePassenger(&outsider);
	Check("remove an outsider: nothing", passengers.NumPassengers == 3 && p1.NextObject == &p2);
	passengers.RemovePassenger(nullptr);
	Check("remove null: nothing", passengers.NumPassengers == 3);
	passengers.RemovePassenger(&p2);
	Check("remove the middle", passengers.NumPassengers == 2 && p1.NextObject == &p3);
	Check("quirk: the removed one keeps its link", p2.NextObject == &p3);
	passengers.RemovePassenger(&p3);
	Check("remove the last", passengers.NumPassengers == 1 && p1.NextObject == nullptr && passengers.FirstPassenger == &p1);
	p1.NextObject = &p3;
	passengers.NumPassengers = 2;
	passengers.RemovePassenger(&p1);
	Check("remove the first", passengers.NumPassengers == 1 && passengers.FirstPassenger == &p3);

	passengers.FirstPassenger = &p1;
	p1.NextObject = &p3;
	passengers.NumPassengers = 2;
	Check("remove first returns it", passengers.RemoveFirstPassenger() == &p1);
	Check("remove first unlinks it", p1.NextObject == nullptr && passengers.FirstPassenger == &p3 && passengers.NumPassengers == 1);
	Check("remove first again", passengers.RemoveFirstPassenger() == &p3 && passengers.FirstPassenger == nullptr && passengers.NumPassengers == 0);
	Check("remove first of none", passengers.RemoveFirstPassenger() == nullptr && passengers.NumPassengers == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
