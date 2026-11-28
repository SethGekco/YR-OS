// BaseNodeClass's constructor and the base-node list's insert (wave 18,
// lower range): the node HouseClass's base planner makes and puts in after
// another.
//
// Expected values by hand from the disassembly.
// VERIFIES 0x50E450
// VERIFIES 0x50EB70
#include "base/baseclass.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"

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

bool Is(BaseNodeClass const & node, int type, short x, short y)
{
	return node.BuildingTypeIndex == type && node.MapCoords.X == x && node.MapCoords.Y == y;
}

void TestConstructor()
{
	CellStruct const cell{12, -3};
	BaseNodeClass const node(7, cell);
	Check("constructor: type and cell", Is(node, 7, 12, -3));
	Check("constructor: not placed, no attempts", !node.Placed && node.Attempts == 0);
	BaseNodeClass const none(-1, CellStruct{0, 0});
	Check("constructor: a node to fill", Is(none, -1, 0, 0) && !none.Placed && none.Attempts == 0);
}

void TestInsert()
{
	DynamicVectorClass<BaseNodeClass> nodes;
	nodes.CapacityIncrement = 2;
	// Empty, no storage: grows by its increment; after -1 is the front.
	Check("empty: in", nodes.InsertAfter(BaseNodeClass(1, CellStruct{1, 1}), -1));
	Check("empty: one node, capacity 2", nodes.Count == 1 && nodes.Capacity == 2 && Is(nodes.Items[0], 1, 1, 1));
	nodes.AddItem(BaseNodeClass(2, CellStruct{2, 2}));
	// Full: grows again; after 0 goes between, the rest moved up.
	Check("middle: in", nodes.InsertAfter(BaseNodeClass(3, CellStruct{3, 3}, true, 5), 0));
	Check("middle: 1, 3, 2", nodes.Count == 3 && nodes.Capacity == 4 && Is(nodes.Items[0], 1, 1, 1)
		&& Is(nodes.Items[1], 3, 3, 3) && Is(nodes.Items[2], 2, 2, 2));
	Check("middle: the node as given", nodes.Items[1].Placed && nodes.Items[1].Attempts == 5);
	// After the last: appended, nothing moved.
	Check("last: in", nodes.InsertAfter(BaseNodeClass(4, CellStruct{4, 4}), 2));
	Check("last: 1, 3, 2, 4", nodes.Count == 4 && Is(nodes.Items[2], 2, 2, 2) && Is(nodes.Items[3], 4, 4, 4));
	// The front of a full list.
	Check("front: in", nodes.InsertAfter(BaseNodeClass(5, CellStruct{5, 5}), -1));
	Check("front: 5, 1, 3, 2, 4", nodes.Count == 5 && nodes.Capacity == 6 && Is(nodes.Items[0], 5, 5, 5)
		&& Is(nodes.Items[1], 1, 1, 1) && Is(nodes.Items[4], 4, 4, 4));
	// After the last, filling the storage.
	Check("fill: in", nodes.InsertAfter(BaseNodeClass(6, CellStruct{6, 6}), 4));
	Check("fill: the last place of the storage", nodes.Count == 6 && nodes.Capacity == 6 && Is(nodes.Items[5], 6, 6, 6));
	DynamicVectorClass<BaseNodeClass> spare;
	spare.SetCapacity(4);
	spare.AddItem(BaseNodeClass(1, CellStruct{1, 1}));
	if constexpr (Fixes::Enabled) {
		// FIX VectorInsertAfterBound: outside the storage nothing (the
		// executable writes there unchecked).
		Check("outside: past the capacity refused", !spare.InsertAfter(BaseNodeClass(9, CellStruct{9, 9}), 3) && spare.Count == 1);
		Check("outside: before the front refused", !spare.InsertAfter(BaseNodeClass(9, CellStruct{9, 9}), -2) && spare.Count == 1);
	}
	// Past the count, inside the storage: written there, one more counted.
	Check("gap: after 1 of 1 writes at 2", spare.InsertAfter(BaseNodeClass(8, CellStruct{8, 8}), 1) && spare.Count == 2
		&& Is(spare.Items[2], 8, 8, 8));
	// Storage not its own, full: no growth.
	BaseNodeClass lent[1];
	DynamicVectorClass<BaseNodeClass> borrowed(1, lent);
	borrowed.AddItem(BaseNodeClass(1, CellStruct{1, 1}));
	Check("lent storage, full: refused", !borrowed.InsertAfter(BaseNodeClass(2, CellStruct{2, 2}), -1)
		&& borrowed.Count == 1 && Is(lent[0], 1, 1, 1));
	// No increment: no growth.
	DynamicVectorClass<BaseNodeClass> fixed;
	fixed.CapacityIncrement = 0;
	Check("no increment: refused", !fixed.InsertAfter(BaseNodeClass(1, CellStruct{1, 1}), -1) && fixed.Count == 0);
}

} // namespace

int main()
{
	TestConstructor();
	TestInsert();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_basenode: all passed\n");
	return 0;
}
