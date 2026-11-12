// VERIFIES 0x7730F0 (WeaponTypeClass::~WeaponTypeClass, deleting)
// VERIFIES 0x75E510 (WarheadTypeClass::~WarheadTypeClass, deleting)
// The weapon and warhead types' destructors (wave 13a): the expired pointer
// is announced to the invalid-type listeners and the rules, and the type
// leaves its array (the warhead also the listener list), the later entries
// moving down. Expected values by hand from the disassembly.
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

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

// A listener on the invalid-type list: records what it is told.
struct Ear : WarheadTypeClass
{
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Told;
		LastObject = object;
		LastRemoved = removed;
	}
	int Told = 0;
	AbstractClass * LastObject = nullptr;
	bool LastRemoved = false;
};

DynamicVectorClass<AbstractClass *> & Listeners()
{
	return PointerExpiredNotification::NotifyInvalidType.Array;
}

bool Listening(AbstractClass const * object)
{
	for (int i = 0; i < Listeners().Count; ++i) {
		if (Listeners().Items[i] == object) {
			return true;
		}
	}
	return false;
}

void TestWeapon(RulesClass & rules, Ear & ear)
{
	WeaponTypeClass * const before = new WeaponTypeClass;
	WeaponTypeClass * const doomed = new WeaponTypeClass;
	WeaponTypeClass * const after = new WeaponTypeClass;
	int const count = WeaponTypeClass::Array.Count;
	WeaponTypeClass::Array.AddItem(before);
	WeaponTypeClass::Array.AddItem(doomed);
	WeaponTypeClass::Array.AddItem(after);
	rules.DropPodWeapon = doomed;
	ear.Told = 0;
	delete doomed;
	Check("weapon: the listener is told, removed", ear.Told == 1 && ear.LastObject == static_cast<AbstractClass *>(doomed)
		&& ear.LastRemoved);
	Check("weapon: the rules drop it", rules.DropPodWeapon == nullptr);
	Check("weapon: one out of the array", WeaponTypeClass::Array.Count == count + 2);
	Check("weapon: the later entry moves down", WeaponTypeClass::Array.Items[count] == before
		&& WeaponTypeClass::Array.Items[count + 1] == after);
	// A type that is not in the array: nothing removed.
	WeaponTypeClass * const stray = new WeaponTypeClass;
	delete stray;
	Check("weapon: a stray leaves the array alone", WeaponTypeClass::Array.Count == count + 2);
	delete before;
	delete after;
	Check("weapon: the array is back", WeaponTypeClass::Array.Count == count);
}

void TestWarhead(RulesClass & rules, Ear & ear)
{
	WarheadTypeClass * const doomed = new WarheadTypeClass;
	WarheadTypeClass * const other = new WarheadTypeClass;
	doomed->DebrisMaximums.AddItem(3);
	WarheadTypeClass * items[3] = {other, doomed, other};
	WarheadTypeClass ** const savedItems = WarheadTypeClass::ArrayItems;
	int const savedCount = WarheadTypeClass::ArrayCount;
	WarheadTypeClass::ArrayItems = items;
	WarheadTypeClass::ArrayCount = 3;
	Listeners().AddItem(doomed);
	rules.C4Warhead = doomed;
	ear.Told = 0;
	delete doomed;
	Check("warhead: the listener is told, removed", ear.Told == 1 && ear.LastObject == static_cast<AbstractClass *>(doomed)
		&& ear.LastRemoved);
	Check("warhead: the rules drop it", rules.C4Warhead == nullptr);
	Check("warhead: one out of the array, the rest moved down", WarheadTypeClass::ArrayCount == 2
		&& items[0] == other && items[1] == other);
	Check("warhead: off the listener list", !Listening(doomed) && Listening(&ear));
	// Only the first match goes.
	items[0] = other;
	items[1] = other;
	WarheadTypeClass::ArrayCount = 2;
	delete other;
	Check("warhead: the first of two entries", WarheadTypeClass::ArrayCount == 1 && items[0] == other);
	WarheadTypeClass::ArrayItems = savedItems;
	WarheadTypeClass::ArrayCount = savedCount;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Ear * const ear = new Ear;
	Listeners().AddItem(ear);
	TestWeapon(rules, *ear);
	TestWarhead(rules, *ear);
	Listeners().RemoveItem(Listeners().FindItemIndex(ear));
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
