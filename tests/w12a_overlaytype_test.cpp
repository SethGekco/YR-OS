// An overlay type's end (wave 12a).
// VERIFIES 0x5FEF30 (OverlayTypeClass::~OverlayTypeClass, deleting)
//
// Expected values by hand from the disassembly: the type is announced as
// gone (removed), leaves OverlayTypeClass::Array (the entries after it move
// down) and then ObjectTypeClass's destructor takes it out of its own list.
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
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

void Test_Destructor()
{
	static RulesClass rules;
	RulesClass * const oldRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const before = OverlayTypeClass::Array.Count;
	int const objectsBefore = ObjectTypeClass::Array.Count;
	{
		Listener listener;
		OverlayTypeClass * const first = new OverlayTypeClass("W12AONE");
		OverlayTypeClass * const middle = new OverlayTypeClass("W12ATWO");
		OverlayTypeClass * const last = new OverlayTypeClass("W12ATHREE");
		Check("made: three listed", OverlayTypeClass::Array.Count == before + 3
			&& ObjectTypeClass::Array.Count == objectsBefore + 3);

		delete middle; // slot 8, flag 1
		Check("gone: announced once, as removed", listener.Heard == 1 && listener.Last == middle
			&& listener.LastRemoved);
		Check("gone: out of Array, the last moved down", OverlayTypeClass::Array.Count == before + 2
			&& OverlayTypeClass::Array.Items[before] == first && OverlayTypeClass::Array.Items[before + 1] == last);
		Check("gone: out of the object types too", ObjectTypeClass::Array.Count == objectsBefore + 2);

		delete last;
		delete first;
		Check("all gone", listener.Heard == 3 && OverlayTypeClass::Array.Count == before
			&& ObjectTypeClass::Array.Count == objectsBefore);

		// A type not listed (the loading constructor lists nothing) is
		// still announced; the list is left alone.
		OverlayTypeClass * const loose = new OverlayTypeClass;
		listener.Heard = 0;
		delete loose;
		Check("a loose type: announced, nothing removed", listener.Heard == 1
			&& OverlayTypeClass::Array.Count == before);
	}
	RulesClass::Instance = oldRules;
}

} // namespace

int main()
{
	Test_Destructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
