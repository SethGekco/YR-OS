// VERIFIES 0x551A90 (LayerClass::AddSorted)
// VERIFIES 0x5519B0 (LayerClass::AddObject)
// VERIFIES 0x40CC00 (LayerClass::RemoveAll)
// VERIFIES 0x40CC10 (LayerClass::vt_entry_24)
// VERIFIES 0x55BAA0 (LogicClass::AddObject)
// VERIFIES 0x55B880 (LogicClass::PointerGotInvalid)
// Expected values by hand: the sort keys are ObjectClass::GetYSort of the
// objects' Location (X + Y), the orders worked out from the pseudocode.
#include "fakes.h"

#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "trigger/tagclass.h"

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
};

// A layer that says how often its Clear slot ran.
class CountingLayer : public LayerClass
{
public:
	void Clear() override
	{
		++Clears;
		LayerClass::Clear();
	}
	int Clears = 0;
};

void Layers()
{
	Thing k10(5, 5);
	Thing k20(15, 5);
	Thing k30(10, 20);
	Thing k20b(5, 15);
	Thing k40(20, 20);
	Thing k5(2, 3);

	LayerClass layer;
	// Unsorted: appended in the order given.
	Check("append 30", layer.AddObject(&k30, false));
	Check("append 10", layer.AddObject(&k10, false));
	Check("appended in order", layer.Count == 2 && layer.Items[0] == &k30 && layer.Items[1] == &k10);
	layer.Clear();

	// Sorted: in front of the first object that sorts after the new one.
	Check("sorted into an empty layer", layer.AddObject(&k20, true));
	Check("sorted before a larger key", layer.AddObject(&k10, true));
	Check("sorted after everything", layer.AddObject(&k30, true));
	Check("10 20 30", layer.Count == 3 && layer.Items[0] == &k10 && layer.Items[1] == &k20 && layer.Items[2] == &k30);
	// An equal key does not sort after: the new one goes behind its equal.
	Check("equal key", layer.AddSorted(&k20b));
	Check("10 20 20b 30", layer.Count == 4 && layer.Items[1] == &k20 && layer.Items[2] == &k20b
		&& layer.Items[3] == &k30);
	Check("the largest", layer.AddSorted(&k40));
	Check("the smallest", layer.AddSorted(&k5));
	Check("5 10 20 20b 30 40", layer.Count == 6 && layer.Items[0] == &k5 && layer.Items[1] == &k10
		&& layer.Items[4] == &k30 && layer.Items[5] == &k40);

	// Only the first object that sorts after counts: in an unsorted layer
	// the new one lands in front of it, whatever follows.
	layer.Clear();
	layer.AddObject(&k30, false);
	layer.AddObject(&k5, false);
	layer.AddSorted(&k20);
	Check("in front of the first larger key", layer.Count == 3 && layer.Items[0] == &k20 && layer.Items[1] == &k30
		&& layer.Items[2] == &k5);
	layer.Clear();

	// A full vector that may not grow refuses both ways.
	ObjectClass * storage[2] = {nullptr, nullptr};
	LayerClass fixed;
	fixed.Items = storage;
	fixed.Capacity = 2;
	fixed.IsAllocated = false;
	fixed.CapacityIncrement = 10;
	Check("fixed: first", fixed.AddObject(&k10, false));
	Check("fixed: second, sorted", fixed.AddObject(&k5, true));
	Check("fixed: order", storage[0] == &k5 && storage[1] == &k10);
	Check("fixed: full, unsorted", !fixed.AddObject(&k20, false));
	Check("fixed: full, sorted", !fixed.AddObject(&k20, true));
	Check("fixed: unchanged", fixed.Count == 2 && storage[0] == &k5 && storage[1] == &k10);
	fixed.Items = nullptr;
	fixed.Capacity = 0;
	fixed.Count = 0;

	// No growth step: an empty vector cannot take anything.
	LayerClass stuck;
	stuck.CapacityIncrement = 0;
	Check("no increment, unsorted", !stuck.AddObject(&k10, false));
	Check("no increment, sorted", !stuck.AddObject(&k10, true));
	Check("no increment: empty", stuck.Count == 0);

	// RemoveAll is the Clear slot; slot 9 does nothing.
	CountingLayer counting;
	counting.AddObject(&k10, false);
	counting.AddObject(&k20, false);
	LayerClass & base = counting;
	base.vt_entry_24();
	Check("slot 9 leaves the layer", counting.Count == 2 && counting.Clears == 0);
	base.RemoveAll();
	Check("RemoveAll clears through the slot", counting.Count == 0 && counting.Clears == 1);
}

void Logic()
{
	LogicClass logic;
	Thing a(10, 10); // key 20
	Thing b(1, 1);   // key 2
	Thing c(5, 5);   // key 10

	Check("add a", logic.AddObject(&a, false) && a.IsInLogic);
	Check("add b sorted", logic.AddObject(&b, true) && b.IsInLogic);
	Check("b in front", logic.Count == 2 && logic.Items[0] == &b && logic.Items[1] == &a);
	// Already listed: true, and not listed again.
	Check("again", logic.AddObject(&a, false) && logic.Count == 2);
	// The flag alone decides: a flagged object that is not listed is not
	// added.
	c.IsInLogic = true;
	Check("flagged only", logic.AddObject(&c, true) && logic.Count == 2);
	c.IsInLogic = false;

	// A full list that cannot grow: false, and the flag stays clear.
	ObjectClass * storage[1] = {nullptr};
	LogicClass fixed;
	fixed.Items = storage;
	fixed.Capacity = 1;
	fixed.IsAllocated = false;
	Check("fixed: first", fixed.AddObject(&c, false) && c.IsInLogic);
	Thing d(0, 0);
	Check("fixed: full", !fixed.AddObject(&d, false) && !d.IsInLogic);
	Check("fixed: full, sorted", !fixed.AddObject(&d, true) && !d.IsInLogic);
	fixed.Items = nullptr;
	fixed.Capacity = 0;
	fixed.Count = 0;

	// PointerGotInvalid: only tags, every occurrence.
	DynamicVectorClass<TagClass *> & tags = LogicClass::LogicTags;
	int const before = tags.Count;
	TagClass one;
	TagClass two;
	TagClass three;
	tags.AddItem(&one);
	tags.AddItem(&two);
	tags.AddItem(&one);
	tags.AddItem(&one);
	tags.AddItem(&three);
	logic.PointerGotInvalid(nullptr, true);
	Check("null changes nothing", tags.Count == before + 5);
	logic.PointerGotInvalid(&a, true);
	Check("an object that is not a tag changes nothing", tags.Count == before + 5);
	logic.PointerGotInvalid(&one, false);
	Check("every occurrence leaves, neighbours too", tags.Count == before + 2 && tags.Items[before] == &two
		&& tags.Items[before + 1] == &three);
	logic.PointerGotInvalid(&one, true);
	Check("a tag that is not listed changes nothing", tags.Count == before + 2);
	logic.PointerGotInvalid(&three, true);
	Check("the last entry", tags.Count == before + 1 && tags.Items[before] == &two);
	logic.PointerGotInvalid(&two, true);
	Check("the list is as it was", tags.Count == before);
	Check("the object list is not touched", logic.Count == 2);
}

} // namespace

int main()
{
	Layers();
	Logic();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
