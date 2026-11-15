// The TiberiumClass destructor (wave 18b): the type leaves the
// invalid-type notification list and Array, other listeners hear of it,
// its own blocks are freed and the spread count is kept. Expected values
// by hand from the pseudocode and the disassembly.
// VERIFIES 0x721880
// VERIFIES 0x723710
#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/priorityqueue.h"
#include "types/tiberiumclass.h"

#include <cstddef>
#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A queue of `capacity` slots as the logic set-up makes one (a heap block
// of Capacity + 1 slots).
PriorityQueueClass * NewQueue(int capacity)
{
	PriorityQueueClass * const queue = new PriorityQueueClass;
	queue->Count = 0;
	queue->Capacity = capacity;
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new(static_cast<std::size_t>(capacity + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	return queue;
}

void TestDestructor()
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const before = TiberiumClass::Array.Count;
	int const listenersBefore = listeners.Count;
	TiberiumClass * const ore = new TiberiumClass("Riparius");
	TiberiumClass * const gems = new TiberiumClass("Cruentus");
	TiberiumClass * const third = new TiberiumClass("Aboreus");
	// The gems' image names the ore: the announcement reaches the gems
	// through the invalid-type list and forgets it.
	gems->Image = reinterpret_cast<OverlayTypeClass *>(ore);

	// Both logics' blocks from the heap, as InitAllSpreadLogic and
	// InitAllGrowthLogic make them.
	ore->SpreadLogic.Count = 5;
	ore->SpreadLogic.Queue = NewQueue(8);
	ore->SpreadLogic.Nodes = static_cast<PriorityQueueNode *>(::operator new(8 * sizeof(PriorityQueueNode)));
	ore->SpreadLogic.CellIndexesWithTiberium = static_cast<bool *>(::operator new(16));
	ore->GrowthLogic.Count = 3;
	ore->GrowthLogic.Queue = NewQueue(8);
	ore->GrowthLogic.Nodes = static_cast<PriorityQueueNode *>(::operator new(8 * sizeof(PriorityQueueNode)));
	ore->GrowthLogic.CellIndexesWithTiberium = static_cast<bool *>(::operator new(16));

	// The complete destructor, called in place so the object can be read
	// afterwards (its storage freed by hand).
	ore->~TiberiumClass();
	Check("destructor: out of Array, the later ones moved up", TiberiumClass::Array.Count == before + 2
		&& TiberiumClass::Array.Items[before] == gems && TiberiumClass::Array.Items[before + 1] == third);
	Check("destructor: out of the invalid-type list", listeners.Count == listenersBefore + 2
		&& listeners.Items[listenersBefore] == gems && listeners.Items[listenersBefore + 1] == third);
	Check("destructor: announced (the gems forget their image)", gems->Image == nullptr);
	Check("destructor: the spread blocks nulled, the count kept", ore->SpreadLogic.Queue == nullptr
		&& ore->SpreadLogic.Nodes == nullptr && ore->SpreadLogic.CellIndexesWithTiberium == nullptr
		&& ore->SpreadLogic.Count == 5);
	Check("destructor: the growth blocks nulled, the count zeroed", ore->GrowthLogic.Queue == nullptr
		&& ore->GrowthLogic.Nodes == nullptr && ore->GrowthLogic.CellIndexesWithTiberium == nullptr
		&& ore->GrowthLogic.Count == 0);
	::operator delete(static_cast<void *>(ore));

	// The deleting destructor: a type that was never listed (the default
	// constructor) is searched for and not found; the others stay.
	TiberiumClass * const loose = new TiberiumClass();
	delete loose;
	Check("deleting: an unlisted type leaves the lists alone", TiberiumClass::Array.Count == before + 2
		&& listeners.Count == listenersBefore + 2);
	delete third;
	delete gems;
	Check("deleting: the lists back as they were", TiberiumClass::Array.Count == before
		&& listeners.Count == listenersBefore);
}

} // namespace

int main()
{
	// The destructors announce the expired pointer, which the rules hear.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
