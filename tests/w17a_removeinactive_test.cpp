// AbstractClass::RemoveAllInactive (wave 17a): DestroyedObjects drained of
// its dead objects. Expected values by hand from the disassembly. Not
// exercised: IsAlive set for an object of exactly BuildingClass, UnitClass,
// InfantryClass or AircraftClass (the tests' objects are fakes derived
// from them, never of exactly one of the four).
// VERIFIES 0x725C70
#include "abstract/abstractclass.h"
#include "trigger/destroyedobjects.h"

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

struct Record
{
	int Releases = 0;
	int Deleted = 0;
};

class Thing : public AbstractClass
{
public:
	Thing(Record & record, bool dead, unsigned long release) : Log(record), Dead(dead), Answer(release) {}
	~Thing() override { ++Log.Deleted; }
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	bool IsDead() const override { return Dead; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		++Log.Releases;
		return Answer;
	}

	Record & Log;
	bool Dead;
	unsigned long Answer;
};

} // namespace

int main()
{
	Record alive1;
	Record alive2;
	Record doomed;
	Record held;
	Thing * const first = new Thing(alive1, false, 1);
	Thing * const second = new Thing(doomed, true, 1);
	Thing * const third = new Thing(alive2, false, 1);
	Thing * const fourth = new Thing(held, true, 0);

	// The dead one twice (both entries go), the one whose Release answers
	// 0 last (it leaves the list but is not deleted).
	DestroyedObjects.AddItem(first);
	DestroyedObjects.AddItem(second);
	DestroyedObjects.AddItem(second);
	DestroyedObjects.AddItem(third);
	DestroyedObjects.AddItem(fourth);
	AbstractClass::RemoveAllInactive();

	Check("the living stay, in order", DestroyedObjects.Count == 2 && DestroyedObjects.Items[0] == first
		&& DestroyedObjects.Items[1] == third);
	Check("the dead one: both entries gone, released and deleted once", doomed.Releases == 1 && doomed.Deleted == 1);
	Check("the living: not released", alive1.Releases == 0 && alive2.Releases == 0 && alive1.Deleted == 0
		&& alive2.Deleted == 0);
	Check("Release answering 0: off the list, not deleted", held.Releases == 1 && held.Deleted == 0);

	// An empty list: nothing happens.
	DestroyedObjects.Clear();
	AbstractClass::RemoveAllInactive();
	Check("empty: still empty", DestroyedObjects.Count == 0);

	delete first;
	delete third;
	delete fourth;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_removeinactive: all passed\n");
	return 0;
}
