// The base plan's node searches and VectorClass<BaseNodeClass>::GetItem.
// Expected values by hand from the disassembly:
// - IsNode (0x42E990) and GetNode (0x42EA30): nothing unless the building's
//   Owner (+0x21C) is the base's (+0x74); then the nodes 0 .. Count - 1
//   (+0x14; Items +0x08, 16 bytes each) in order: a node whose type index
//   (+0x00) is the building's type's ArrayIndex (+0x520, +0xDF8) asks the
//   building's GetMapCoords (slot 110) and compares the answer's X and Y
//   words with the node's (+0x04, +0x06), through the pointer the slot
//   answers. The first match: true / the node's address; none: false /
//   null. Placed (+0x08) is not read.
// - FirstUnplacedNode (0x42F340): the first node of the type's ArrayIndex
//   whose Placed byte is 0, else null; no other test.
// - GetItem (0x42F3F0): the node at Items (+0x04) + 16 * index copied into
//   the caller's result (dwords +0, +4, +0xC, the byte +8), unchecked.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// A building whose slot 110 answers a cell of its own (not the caller's
// buffer) and counts the questions.
class Probe : public FakeBuilding
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		++Asked;
		result->X = -100; // the caller's buffer is not the answer
		result->Y = -100;
		return &Answer;
	}
	mutable CellStruct Answer{0, 0};
	mutable int Asked = 0;
};

BaseNodeClass Node(int type, short x, short y, bool placed, int attempts = 0)
{
	return BaseNodeClass(type, CellStruct{x, y}, placed, attempts);
}

void TestIsAndGetNode()
{
	BuildingTypeClass type;
	type.ArrayIndex = 1;
	HouseClass house;
	HouseClass enemy;
	Probe building;
	building.Type = &type;
	building.Owner = &house;

	BaseNodeClass nodes[5] = {
		Node(3, 7, 8, false),
		Node(1, 7, 8, true), // placed: still a match
		Node(1, 9, 9, false),
		Node(1, 7, 8, false),
		Node(1, 20, 20, false), // past Count
	};
	BaseClass base;
	base.Owner = &house;
	base.BaseNodes.Items = nodes;
	base.BaseNodes.Capacity = 5;
	base.BaseNodes.IsAllocated = false;
	base.BaseNodes.Count = 4;

	building.Answer = CellStruct{7, 8};
	building.Asked = 0;
	Check("is node: the first match of type and cell", base.IsNode(&building) && building.Asked == 1);
	building.Asked = 0;
	Check("get node: that node, asked once (the other type is passed over)", base.GetNode(&building) == &nodes[1]
		&& building.Asked == 1);

	building.Answer = CellStruct{9, 9};
	building.Asked = 0;
	Check("get node: the second of the type", base.GetNode(&building) == &nodes[2] && building.Asked == 2);
	building.Asked = 0;
	Check("is node: the second of the type", base.IsNode(&building) && building.Asked == 2);

	// X alike, Y not; Y alike, X not: no match, every node of the type asked.
	building.Answer = CellStruct{7, 9};
	building.Asked = 0;
	Check("is node: X alone does not match", !base.IsNode(&building) && building.Asked == 3);
	building.Answer = CellStruct{9, 8};
	building.Asked = 0;
	Check("get node: Y alone does not match", base.GetNode(&building) == nullptr && building.Asked == 3);

	// Only Count nodes are searched.
	building.Answer = CellStruct{20, 20};
	Check("is/get node: past Count not found", !base.IsNode(&building) && base.GetNode(&building) == nullptr);

	// Another type: nothing asked.
	type.ArrayIndex = 2;
	building.Answer = CellStruct{7, 8};
	building.Asked = 0;
	Check("is/get node: no node of the type, nothing asked", !base.IsNode(&building)
		&& base.GetNode(&building) == nullptr && building.Asked == 0);
	type.ArrayIndex = 3;
	Check("is/get node: the first node's type", base.IsNode(&building) && base.GetNode(&building) == &nodes[0]);

	// Another owner: nothing searched.
	building.Owner = &enemy;
	building.Asked = 0;
	Check("is/get node: another owner, nothing asked", !base.IsNode(&building)
		&& base.GetNode(&building) == nullptr && building.Asked == 0);
	base.Owner = nullptr;
	building.Owner = nullptr;
	Check("is/get node: both owners null are the same owner", base.IsNode(&building)
		&& base.GetNode(&building) == &nodes[0]);

	base.BaseNodes.Count = 0;
	building.Asked = 0;
	Check("is/get node: an empty plan", !base.IsNode(&building) && base.GetNode(&building) == nullptr
		&& building.Asked == 0);
	base.BaseNodes.Items = nullptr;
	base.BaseNodes.Capacity = 0;
	Retire(building);
}

void TestFirstUnplaced()
{
	BuildingTypeClass two;
	two.ArrayIndex = 2;
	BuildingTypeClass one;
	one.ArrayIndex = 1;
	BuildingTypeClass five;
	five.ArrayIndex = 5;
	BaseNodeClass nodes[5] = {
		Node(2, 1, 1, true),
		Node(1, 2, 2, true),
		Node(2, 3, 3, false),
		Node(2, 4, 4, false),
		Node(5, 5, 5, false), // past Count
	};
	BaseClass base;
	base.BaseNodes.Items = nodes;
	base.BaseNodes.Capacity = 5;
	base.BaseNodes.IsAllocated = false;
	base.BaseNodes.Count = 4;
	Check("first unplaced: the first of the type not placed", base.FirstUnplacedNode(&two) == &nodes[2]);
	Check("first unplaced: every one placed", base.FirstUnplacedNode(&one) == nullptr);
	Check("first unplaced: past Count not found", base.FirstUnplacedNode(&five) == nullptr);
	nodes[0].Placed = false;
	Check("first unplaced: the first once unplaced", base.FirstUnplacedNode(&two) == &nodes[0]);
	base.BaseNodes.Count = 0;
	Check("first unplaced: an empty plan", base.FirstUnplacedNode(&two) == nullptr);
	base.BaseNodes.Items = nullptr;
	base.BaseNodes.Capacity = 0;
}

void TestGetItem()
{
	BaseNodeClass nodes[3] = {
		Node(4, 10, -11, true, 7),
		Node(-1, 0x7FFF, 0, false, -3),
		Node(9, 1, 2, true, 0x12345678),
	};
	DynamicVectorClass<BaseNodeClass> vector;
	vector.Items = nodes;
	vector.Capacity = 3;
	vector.IsAllocated = false;
	vector.Count = 1;
	BaseNodeClass const a = vector.VectorClass<BaseNodeClass>::GetItem(0);
	Check("get item: the node copied", a.BuildingTypeIndex == 4 && a.MapCoords.X == 10 && a.MapCoords.Y == -11
		&& a.Placed && a.Attempts == 7);
	BaseNodeClass const b = vector.VectorClass<BaseNodeClass>::GetItem(1);
	Check("get item: unchecked against Count", b.BuildingTypeIndex == -1 && b.MapCoords.X == 0x7FFF
		&& b.MapCoords.Y == 0 && !b.Placed && b.Attempts == -3);
	VectorClass<BaseNodeClass> const & slot = vector;
	BaseNodeClass const c = slot.GetItem(2);
	Check("get item: slot 6", c.BuildingTypeIndex == 9 && c.MapCoords.X == 1 && c.MapCoords.Y == 2 && c.Placed
		&& c.Attempts == 0x12345678);
	vector.Items = nullptr;
	vector.Capacity = 0;
	vector.Count = 0;
}

} // namespace

int main()
{
	static World theWorld;
	// VERIFIES 0x42E990
	// VERIFIES 0x42EA30
	TestIsAndGetNode();
	// VERIFIES 0x42F340
	TestFirstUnplaced();
	// VERIFIES 0x42F3F0
	TestGetItem();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
