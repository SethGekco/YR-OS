// The planning mode's answer for the selection (wave 15b, upper range).
// Expected values by hand from the disassembly: the count (0xA8ECC8) is
// read once before the loop, the items (0xA8ECBC) each time round; slot
// 303 is asked first, then WhatAmI (slot 11) twice for the first object
// that cannot use waypoints.
// VERIFIES 0x639DA0
#include "fakes.h"

#include "object/objectclass.h"
#include "planning/planningtokenclass.h"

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

// A techno whose answer to slot 303 is set; it counts the questions and
// can grow the selection's count while it is asked.
class Walker : public FakeTechno
{
public:
	explicit Walker(AbstractType kind, bool waypoints) : FakeTechno(kind), Waypoints(waypoints) {}
	bool CanUseWaypoint() const override
	{
		++Asked;
		if (GrowSelection) {
			++ObjectClass::CurrentObjects.Count;
		}
		return Waypoints;
	}
	bool Waypoints;
	bool GrowSelection = false;
	mutable int Asked = 0;
};

// The selection lent for one answer.
int Answer(ObjectClass ** items, int count)
{
	DynamicVectorClass<ObjectClass *> & vector = ObjectClass::CurrentObjects;
	ObjectClass ** const savedItems = vector.Items;
	int const savedCount = vector.Count;
	vector.Items = items;
	vector.Count = count;
	int const answer = Planning::SelectionMode();
	vector.Items = savedItems;
	vector.Count = savedCount;
	return answer;
}

} // namespace

int main()
{
	Walker unit(AbstractType::Unit, true);
	Walker infantry(AbstractType::Infantry, true);
	Walker plane(AbstractType::Aircraft, false);
	Walker building(AbstractType::Building, false);
	Walker stuck(AbstractType::Unit, false);
	FakeObject thing(AbstractType::Unit);

	Check("nothing selected: -1", Answer(nullptr, 0) == -1);
	{
		ObjectClass * items[] = {&unit, &infantry};
		Check("all can use waypoints: -1", Answer(items, 2) == -1 && unit.Asked == 1 && infantry.Asked == 1);
	}
	{
		ObjectClass * items[] = {&unit, &plane, &building};
		Check("an aircraft first: 0", Answer(items, 3) == 0 && building.Asked == 0);
	}
	{
		ObjectClass * items[] = {&unit, &building, &plane};
		Check("a building first: 1", Answer(items, 3) == 1 && plane.Asked == 1);
	}
	{
		ObjectClass * items[] = {&stuck, &plane};
		Check("another kind that cannot: 2", Answer(items, 2) == 2);
	}
	{
		ObjectClass * items[] = {&unit, &thing, &plane};
		Check("not a techno: 2", Answer(items, 3) == 2);
	}
	{
		ObjectClass * items[] = {&unit, nullptr, &plane};
		Check("a null entry: 2", Answer(items, 3) == 2);
	}
	{
		// The count is read once: the entry past it is not looked at, though
		// the first answer grew the count.
		unit.GrowSelection = true;
		unit.Asked = 0;
		ObjectClass * items[] = {&unit, &plane};
		Check("the count read once", Answer(items, 1) == -1 && unit.Asked == 1);
		unit.GrowSelection = false;
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w15u_planselect: all passed\n");
	return 0;
}
