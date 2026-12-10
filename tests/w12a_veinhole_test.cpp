// The rest of VeinholeMonsterClass (wave 12a), the heap's Pop and Clear,
// TacticalClass::AddSelectable and the particle type lookup the gas cloud
// uses.
// VERIFIES 0x74C9F0 (VeinholeMonsterClass::~VeinholeMonsterClass)
// VERIFIES 0x74F340 (VeinholeMonsterClass::~VeinholeMonsterClass (deleting))
// VERIFIES 0x74F6F0 (DynamicVectorClass<VeinholeMonsterClass *>::RemoveItem)
// VERIFIES 0x74CE50 (VeinholeMonsterClass::Update)
// VERIFIES 0x74D430 (VeinholeMonsterClass::DrawAll)
// VERIFIES 0x74D450 (VeinholeMonsterClass::TheaterInit)
// VERIFIES 0x74D490 (VeinholeMonsterClass::DrawIt)
// VERIFIES 0x74D7C0 (VeinholeMonsterClass::UpdateGrowth)
// VERIFIES 0x74DC00 (VeinholeMonsterClass::ShrinkStep (?))
// VERIFIES 0x74DE90 (VeinholeMonsterClass::InitVeinGrowthData)
// VERIFIES 0x74E1C0 (VeinholeMonsterClass::RecalculateCellVector)
// VERIFIES 0x74E8A0 (VeinholeMonsterClass::FreeGrowthData (?))
// VERIFIES 0x74E930 (VeinholeMonsterClass::Recalculate)
// VERIFIES 0x74EF10 (VeinholeMonsterClass::RemoveFrom)
// VERIFIES 0x74C420 (VeinholeMonsterClass::VeinholeMonsterClass(NoInit))
// VERIFIES 0x74EA70 (VeinholeMonsterClass::LoadVector)
// VERIFIES 0x74ED60 (VeinholeMonsterClass::SaveVector)
// VERIFIES 0x5F3B50 (ObjectClass::ObjectClass(NoInit))
// VERIFIES 0x5AC960 (PriorityQueueClass::Pop (?))
// VERIFIES 0x74F620 (PriorityQueueClass::Clear (?))
// VERIFIES 0x6D9EF0 (TacticalClass::AddSelectable)
// VERIFIES 0x644BE0 (ParticleTypeClass::ParticleTypeClass(char const *))
// VERIFIES 0x645430 (ParticleTypeClass::FindOrAllocate)
//
// Expected values by hand from the disassembly. Random results are checked
// against a second generator with the same seed (as w11l_veins_test.cpp
// does), and where a branch needs a particular number the seed is found by
// running such a twin. The neighbours are those of Unsorted::AdjacentCell
// (north one row up, east one column right). In the test world the surface
// index of (x, y) is (x + y - 5) * 4 + (x - y + 3) / 2. The saved-game
// layout is checked at the offsets the disassembly reads and writes; the
// object image is Pack_Image's (not a game function), checked at the
// original offsets.
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "convert/colorscheme.h"
#include "mix/mixfileclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particletypeclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/priorityqueue.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "terrain/veinholemonsterclass.h"
#include "theater/theater.h"
#include "w18a_testqueue.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

OverlayTypeClass * overlayItems[0x80];

int Magnitude(int n)
{
	return n < 0 ? static_cast<int>(0u - static_cast<unsigned>(n)) : n;
}

void Veins(int x, int y, int frame)
{
	world.At(x, y).OverlayTypeIndex = 0x7E;
	world.At(x, y).OverlayData = static_cast<unsigned char>(frame);
}

int Index(int x, int y)
{
	return ToSurfaceIndex(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool IsCell(PriorityQueueNode const * node, int x, int y)
{
	unsigned const word = static_cast<unsigned>(node->Unknown00);
	return static_cast<short>(word & 0xFFFFu) == x && static_cast<short>(word >> 16) == y;
}

void SetNode(PriorityQueueNode & node, int x, int y, float key)
{
	node.Unknown00 = static_cast<int>(static_cast<unsigned short>(x) | (static_cast<unsigned>(static_cast<unsigned short>(y)) << 16));
	node.Key = key;
}

// The first seed from 1 on whose first Random() passes `test`.
unsigned SeedWhere(std::function<bool(int)> const & test)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer twin(seed);
		if (test(twin.Random())) {
			return seed;
		}
	}
}

// The same for the first RandomRanged(0, 0x7FFFFFFE).
unsigned RangedSeedWhere(std::function<bool(int)> const & test)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer twin(seed);
		if (test(twin.RandomRanged(0, 0x7FFFFFFE))) {
			return seed;
		}
	}
}

// A monster at (x, y), listed in Array, without growth data.
VeinholeMonsterClass * NewMonster(int x, int y)
{
	VeinholeMonsterClass * const monster = new VeinholeMonsterClass;
	monster->Position = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	VeinholeMonsterClass::Array.AddItem(monster);
	return monster;
}

// The growth data as the constructor makes it: [General]
// MaxVeinholeGrowth nodes, an empty heap of that capacity, a zeroed vein
// map, and the shared map when there is none.
void GiveGrowthData(VeinholeMonsterClass * monster)
{
	int const growth = world.Rules.MaxVeinholeGrowth;
	std::size_t const size = static_cast<std::size_t>(SurfaceDataCount());
	monster->Nodes = static_cast<PriorityQueueNode *>(::operator new(static_cast<std::size_t>(growth) * sizeof(PriorityQueueNode)));
	PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass)));
	queue->Count = 0;
	queue->Capacity = growth;
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0});
	queue->Nodes = static_cast<PriorityQueueNode **>(::operator new((static_cast<std::size_t>(growth) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= growth; ++i) {
		queue->Nodes[i] = nullptr;
	}
	monster->Queue = queue;
	monster->NextFreeNodeIndex = 0;
	monster->CellIndexesWithVeins = static_cast<unsigned char *>(::operator new(size));
	std::memset(monster->CellIndexesWithVeins, 0, size);
	if (VeinholeMonsterClass::SharedVeinMap == nullptr) {
		VeinholeMonsterClass::SharedVeinMap = static_cast<unsigned char *>(::operator new(size));
	}
	std::memset(VeinholeMonsterClass::SharedVeinMap, 0, size);
}

// Both byte maps at the cell.
bool Marked(VeinholeMonsterClass const * monster, int x, int y)
{
	int const index = Index(x, y);
	return monster->CellIndexesWithVeins[index] == 1 && VeinholeMonsterClass::SharedVeinMap[index] == 1;
}

bool Unmarked(VeinholeMonsterClass const * monster, int x, int y)
{
	int const index = Index(x, y);
	return monster->CellIndexesWithVeins[index] == 0 && VeinholeMonsterClass::SharedVeinMap[index] == 0;
}

void Mark(VeinholeMonsterClass * monster, int x, int y)
{
	int const index = Index(x, y);
	monster->CellIndexesWithVeins[index] = 1;
	VeinholeMonsterClass::SharedVeinMap[index] = 1;
}

void TestHeap()
{
	PriorityQueueNode nodes[5]{};
	PriorityQueueNode * slots[9] = {};
	TestQueue heap{};
	heap.Capacity = 8;
	heap.Nodes = slots;
	heap.RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0});
	float const keys[5] = {5.0f, 3.0f, 8.0f, 1.0f, 4.0f};
	for (int i = 0; i < 5; ++i) {
		nodes[i].Key = keys[i];
		heap.Insert(&nodes[i]);
	}
	// 5; 3 rises over it; 8 stays; 1 rises to the top; 4 stays under 3.
	Check("heap: the inserts", heap.Count == 5 && slots[1] == &nodes[3] && slots[2] == &nodes[1] && slots[3] == &nodes[2]
		&& slots[4] == &nodes[0] && slots[5] == &nodes[4]);
	Check("heap: LMost and RMost bracket the nodes", heap.LMost == &nodes[4] && heap.RMost == &nodes[0]);

	// Pop: the top goes, the last node (4) takes its place and sinks
	// below the smaller child (3).
	Check("pop: the smallest", heap.Pop() == &nodes[3]);
	Check("pop: the last node sinks", heap.Count == 4 && slots[1] == &nodes[1] && slots[2] == &nodes[4]
		&& slots[3] == &nodes[2] && slots[4] == &nodes[0] && slots[5] == nullptr);
	Check("pop: in key order", heap.Pop() == &nodes[1] && heap.Pop() == &nodes[4] && heap.Pop() == &nodes[0]
		&& heap.Pop() == &nodes[2]);
	Check("pop: an empty heap answers null", heap.Pop() == nullptr && heap.Count == 0 && slots[1] == nullptr);

	// Equal keys: the top stays (the comparisons are strict).
	PriorityQueueNode a{0, 2.0f};
	PriorityQueueNode b{0, 2.0f};
	PriorityQueueNode c{0, 2.0f};
	heap.Insert(&a);
	heap.Insert(&b);
	heap.Insert(&c);
	Check("pop: equal keys, the last node stays on top", heap.Pop() == &a && slots[1] == &c && slots[2] == &b);
	heap.Clear();

	// A heap at its capacity (Count + 1 must stay below it) takes no more.
	heap.Capacity = 3;
	heap.Insert(&nodes[0]);
	heap.Insert(&nodes[1]);
	PriorityQueueNode * const lmost = heap.LMost;
	heap.Insert(&nodes[4]);
	Check("insert: a full heap takes no more", heap.Count == 2 && slots[3] == nullptr && heap.LMost == lmost);

	// Clear nulls the entries 0 .. Count; the rest and LMost and RMost stay.
	slots[0] = &nodes[2];
	slots[3] = &nodes[3];
	PriorityQueueNode * const rmost = heap.RMost;
	heap.Clear();
	Check("clear: entries 0 to Count", heap.Count == 0 && slots[0] == nullptr && slots[1] == nullptr && slots[2] == nullptr
		&& slots[3] == &nodes[3] && heap.LMost == lmost && heap.RMost == rmost);
}

void TestSelectable()
{
	world.Reset();
	VeinholeMonsterClass * const object = NewMonster(12, 12);
	TacticalClass & tactical = world.Tactical;
	tactical.TacticalPos = Point2D{100, 50};
	tactical.SelectableCount = 0;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Check("selectable: 32 pixels out is still in", tactical.AddSelectable(object, -32, -32) && tactical.SelectableCount == 1);
	TacticalSelectableStruct const & first = TacticalClass::TacticalSelectables[0];
	Check("selectable: the object at its map point", first.Object == object && first.X == 68 && first.Y == 18);
	Check("selectable: 33 left", !tactical.AddSelectable(object, -33, 0));
	Check("selectable: 33 up", !tactical.AddSelectable(object, 0, -33));
	Check("selectable: 33 right", !tactical.AddSelectable(object, 673, 0));
	Check("selectable: 33 down", !tactical.AddSelectable(object, 0, 433));
	Check("selectable: the far corner", tactical.AddSelectable(object, 672, 432) && tactical.SelectableCount == 2
		&& TacticalClass::TacticalSelectables[1].X == 772 && TacticalClass::TacticalSelectables[1].Y == 482);
	tactical.SelectableCount = 500;
	Check("selectable: 500 at most", !tactical.AddSelectable(object, 0, 0) && tactical.SelectableCount == 500);
	tactical.SelectableCount = 0;
	tactical.TacticalPos = Point2D{0, 0};
	delete object;
}

void TestParticleType()
{
	int const before = ParticleTypeClass::Array.Count;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	Check("particle type: <none> is none", ParticleTypeClass::FindOrAllocate("<none>") == -1
		&& ParticleTypeClass::Array.Count == before);
	int const made = ParticleTypeClass::FindOrAllocate("W12AGAS");
	Check("particle type: a new name is made and appended", made == before && ParticleTypeClass::Array.Count == before + 1);
	if (made != before) {
		return;
	}
	ParticleTypeClass * const type = ParticleTypeClass::Array.Items[made];
	Check("particle type: named", std::strcmp(type->ID, "W12AGAS") == 0);
	Check("particle type: the defaults", type->XVelocity == 1 && type->YVelocity == 1 && type->MinZVelocity == 0
		&& type->ZVelocityRange == 1 && type->ColorSpeed == 0.0 && type->MaxDC == 0 && type->MaxEC == 1
		&& type->Warhead == nullptr && type->NumLoopFrames == 1 && type->StateAIAdvance == 4
		&& type->Translucent25State == 0xFF && type->Translucent50State == 0xFF && type->NextParticle == -1
		&& type->BehavesLike == -1 && type->ColorList.Count == 0 && type->ColorList.CapacityIncrement == 10
		&& !type->IsLogic);
	AbstractClass * const listener = type;
	Check("particle type: listed for invalid types", listeners.FindItemIndex(listener) != -1);
	Check("particle type: found again, in any case", ParticleTypeClass::FindOrAllocate("w12aGas") == made
		&& ParticleTypeClass::Array.Count == before + 1);
	delete type;
	Check("particle type: gone from both lists", ParticleTypeClass::Array.Count == before
		&& listeners.FindItemIndex(listener) == -1);
}

void TestRemoveFrom()
{
	world.Reset();
	World::Forget();
	world.Rules.MaxVeinholeGrowth = 200;
	VeinholeMonsterClass * const monster = NewMonster(12, 12);
	GiveGrowthData(monster);
	CellClass & cell = world.At(6, 6);

	// Not a full vein: nothing.
	Veins(6, 6, 0x2F);
	monster->VeinCount = 10;
	Randomizer twin = world.Scenario.Random;
	monster->RemoveFrom(&cell);
	Check("remove from: an edge is left alone", cell.OverlayTypeIndex == 0x7E && cell.OverlayData == 0x2F
		&& monster->VeinCount == 10 && world.Scenario.Random.Random() == twin.Random());

	// A lone full vein with a vein edge north: both go (RemoveVeins), the
	// edge's node leaves the heap, and the five cells leave both maps.
	world.Reset();
	Veins(6, 6, 0x30);
	Veins(6, 5, 5);
	Mark(monster, 6, 6);
	Mark(monster, 6, 5);
	Mark(monster, 7, 6);
	Mark(monster, 6, 7);
	Mark(monster, 5, 6);
	// The heap A1 P5 B2 X6 Y7 Z3, X being the edge cell north.
	PriorityQueueNode * const nodes = monster->Nodes;
	SetNode(nodes[0], 4, 4, 1.0f);
	SetNode(nodes[1], 5, 4, 5.0f);
	SetNode(nodes[2], 4, 5, 2.0f);
	SetNode(nodes[3], 6, 5, 6.0f);
	SetNode(nodes[4], 8, 8, 7.0f);
	SetNode(nodes[5], 5, 5, 3.0f);
	for (int i = 0; i < 6; ++i) {
		monster->Queue->Insert(&nodes[i]);
	}
	monster->NextFreeNodeIndex = 6;
	PriorityQueueNode ** const slots = monster->Queue->Nodes;
	Check("remove from: the heap as built", slots[1] == &nodes[0] && slots[2] == &nodes[1] && slots[3] == &nodes[2]
		&& slots[4] == &nodes[3] && slots[5] == &nodes[4] && slots[6] == &nodes[5]);
	twin = world.Scenario.Random;
	monster->RemoveFrom(&cell);
	Check("remove from: the veins go", cell.OverlayTypeIndex == -1 && world.At(6, 5).OverlayTypeIndex == -1);
	CheckIs("remove from: one vein fewer", monster->VeinCount, 9);
	// X leaves position 4: the last node (Z, 3) rises over P (5) to 2.
	Check("remove from: the edge's node leaves the heap", monster->Queue->Count == 5 && slots[1] == &nodes[0]
		&& slots[2] == &nodes[5] && slots[3] == &nodes[2] && slots[4] == &nodes[1] && slots[5] == &nodes[4]);
	Check("remove from: the cell and its bare sides leave both maps", Unmarked(monster, 6, 6) && Unmarked(monster, 6, 5)
		&& Unmarked(monster, 7, 6) && Unmarked(monster, 6, 7) && Unmarked(monster, 5, 6));
	Check("remove from: no node made, no number drawn", monster->NextFreeNodeIndex == 6
		&& world.Scenario.Random.Random() == twin.Random());

	// A full vein next to another keeps an edge picture: it is due again
	// (a node keyed frame / 50 plus a random 1 to 50) and stays marked.
	world.Reset();
	monster->Queue->Clear();
	monster->NextFreeNodeIndex = 0;
	Veins(6, 6, 0x30);
	Veins(7, 6, 0x31);
	Unsorted::CurrentFrame = 100;
	twin = world.Scenario.Random;
	monster->RemoveFrom(&cell);
	int const pick = Magnitude(twin.Random() % 3);
	int const due = 100 / 50 + Magnitude(twin.Random() % 50) + 1;
	Check("remove from: an edge picture east", cell.OverlayTypeIndex == 0x7E && cell.OverlayData == 2 * 3 + pick);
	Check("remove from: due again", monster->NextFreeNodeIndex == 1 && monster->Queue->Count == 1 && slots[1] == &nodes[0]
		&& IsCell(&nodes[0], 6, 6) && nodes[0].Key == static_cast<float>(due));
	Check("remove from: marked", Marked(monster, 6, 6) && world.At(7, 6).OverlayData == 0x31);
	Check("remove from: two numbers drawn", world.Scenario.Random.Random() == twin.Random());

	// A dead monster makes no node and leaves the maps alone.
	world.Reset();
	monster->Queue->Clear();
	monster->NextFreeNodeIndex = 0;
	monster->IsDead = true;
	Veins(6, 6, 0x30);
	Veins(7, 6, 0x31);
	VeinholeMonsterClass::SharedVeinMap[Index(6, 6)] = 0;
	monster->CellIndexesWithVeins[Index(6, 6)] = 0;
	monster->RemoveFrom(&cell);
	Check("remove from: dead, no node", cell.OverlayTypeIndex == 0x7E && monster->NextFreeNodeIndex == 0
		&& monster->Queue->Count == 0 && Unmarked(monster, 6, 6));

	world.Reset();
	delete monster;
}

void TestGrowth()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	world.Scenario.VeinGrowthEnabled = true;
	Unsorted::CurrentFrame = 100;
	VeinholeMonsterClass * const monster = NewMonster(12, 12);
	GiveGrowthData(monster);
	PriorityQueueNode * const nodes = monster->Nodes;
	PriorityQueueNode ** const slots = monster->Queue->Nodes;
	Veins(6, 6, 0x30);
	SetNode(nodes[0], 6, 6, 0.0f);
	monster->Queue->Insert(&nodes[0]);
	monster->NextFreeNodeIndex = 1;

	// The guards: no number is drawn, nothing changes.
	Randomizer twin = world.Scenario.Random;
	monster->NextFreeNodeIndex = 161;
	monster->UpdateGrowth();
	monster->NextFreeNodeIndex = 1;
	monster->VeinCount = 101;
	monster->UpdateGrowth();
	monster->VeinCount = 0;
	world.Scenario.VeinGrowthEnabled = false;
	monster->UpdateGrowth();
	world.Scenario.VeinGrowthEnabled = true;
	Check("growth: the guards", monster->Queue->Count == 1 && world.Scenario.Random.Random() == twin.Random());

	// One step (the seed's first number a multiple of 5): the full vein
	// offers its four sides, each due frame / 50 plus a random 1 to 50.
	unsigned const one = SeedWhere([](int draw) { return Magnitude(draw) % 5 == 0; });
	world.Scenario.Random = Randomizer(one);
	twin = Randomizer(one);
	monster->UpdateGrowth();
	twin.Random();
	int const sides[4][2] = {{6, 5}, {7, 6}, {6, 7}, {5, 6}};
	bool made = monster->NextFreeNodeIndex == 5 && monster->Queue->Count == 4;
	bool marked = monster->CellIndexesWithVeins[Index(6, 6)] == 1;
	float smallest = 1000.0f;
	for (int i = 0; i < 4; ++i) {
		float const key = static_cast<float>(2 + Magnitude(twin.Random() % 50) + 1);
		made = made && IsCell(&nodes[1 + i], sides[i][0], sides[i][1]) && nodes[1 + i].Key == key;
		marked = marked && Marked(monster, sides[i][0], sides[i][1]);
		if (key < smallest) {
			smallest = key;
		}
	}
	Check("growth: four sides, in facing order, keyed by the turn", made);
	Check("growth: the sides and the cell are marked", marked);
	Check("growth: the earliest on top", slots[1] != nullptr && slots[1]->Key == smallest);
	Check("growth: five numbers drawn", world.Scenario.Random.Random() == twin.Random());
	CheckIs("growth: a full vein is not counted", monster->VeinCount, 0);

	// A node on a bare cell grows veins there (counted).
	world.Reset();
	monster->Queue->Clear();
	std::memset(VeinholeMonsterClass::SharedVeinMap, 0, static_cast<std::size_t>(SurfaceDataCount()));
	SetNode(nodes[0], 6, 6, 0.0f);
	monster->Queue->Insert(&nodes[0]);
	monster->NextFreeNodeIndex = 1;
	world.Scenario.Random = Randomizer(one);
	monster->UpdateGrowth();
	Check("growth: a bare cell grows a full vein", world.At(6, 6).OverlayTypeIndex == 0x7E
		&& world.At(6, 6).OverlayData >= 0x30 && world.At(6, 6).OverlayData <= 0x32 && monster->VeinCount == 1
		&& monster->CellIndexesWithVeins[Index(6, 6)] == 1);

	// ShrinkStep: one step (the seed's first number a multiple of 4)
	// removes the earliest cell's veins.
	world.Reset();
	monster->Queue->Clear();
	Veins(6, 6, 0x30);
	Veins(9, 9, 0x31);
	SetNode(nodes[0], 6, 6, 1.0f);
	SetNode(nodes[1], 9, 9, 2.0f);
	monster->Queue->Insert(&nodes[0]);
	monster->Queue->Insert(&nodes[1]);
	monster->IsDead = true;
	monster->VeinCount = 5;
	unsigned const shrinkOne = SeedWhere([](int draw) { return Magnitude(draw) % 4 == 0; });
	world.Scenario.Random = Randomizer(shrinkOne);
	twin = Randomizer(shrinkOne);
	monster->ShrinkStep();
	twin.Random();
	Check("shrink: the earliest cell's veins go", world.At(6, 6).OverlayTypeIndex == -1
		&& world.At(9, 9).OverlayTypeIndex == 0x7E && monster->VeinCount == 4);
	Check("shrink: one node left", monster->Queue->Count == 1 && slots[1] == &nodes[1]);
	Check("shrink: one number drawn", world.Scenario.Random.Random() == twin.Random());

	world.Reset();
	delete monster;
	world.Scenario.VeinGrowthEnabled = false;
}

void TestCellVector()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	VeinholeMonsterClass * const monster = NewMonster(6, 6);
	GiveGrowthData(monster);
	Veins(6, 6, 0x30);
	Veins(7, 6, 0x05);
	Veins(8, 6, 0x32);
	Veins(9, 6, 0x31);
	Veins(10, 6, 0x34);
	Veins(9, 7, 0x07);
	monster->CellIndexesWithVeins[5] = 1;
	monster->NextFreeNodeIndex = 9;
	monster->VeinCount = 9;
	monster->RecalculateCellVector();
	// The 5 x 5 cells: (6, 6) and (8, 6) full (1 each), (7, 6) a node. The
	// flood from (8, 6): (9, 6) full (counted twice), (9, 7) an edge where
	// veins grow (a node, counted once); from (9, 6): (10, 6) at 0x34, taken
	// as full here (counted twice).
	CheckIs("cell vector: the vein count", monster->VeinCount, 7);
	Check("cell vector: two nodes, key 0", monster->NextFreeNodeIndex == 2 && monster->Queue->Count == 2
		&& IsCell(&monster->Nodes[0], 7, 6) && monster->Nodes[0].Key == 0.0f && IsCell(&monster->Nodes[1], 9, 7)
		&& monster->Nodes[1].Key == 0.0f && monster->Queue->Nodes[1] == &monster->Nodes[0]
		&& monster->Queue->Nodes[2] == &monster->Nodes[1]);
	int const cells[6][2] = {{6, 6}, {7, 6}, {8, 6}, {9, 6}, {10, 6}, {9, 7}};
	bool flagged = true;
	bool marked = true;
	for (auto const & at : cells) {
		flagged = flagged && (world.At(at[0], at[1]).Flags & static_cast<unsigned>(CellFlag::Veinhole)) != 0;
		marked = marked && Marked(monster, at[0], at[1]);
	}
	Check("cell vector: every cell reached is flagged and marked", flagged && marked);
	Check("cell vector: the old map is cleared first", monster->CellIndexesWithVeins[5] == 0);
	Check("cell vector: a bare cell is not flagged", (world.At(7, 7).Flags & static_cast<unsigned>(CellFlag::Veinhole)) == 0);
	world.Reset();
	delete monster;
}

void TestInit()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	VeinholeMonsterClass * const live = NewMonster(6, 6);
	VeinholeMonsterClass * const dead = NewMonster(12, 12);
	dead->IsDead = true;
	dead->VeinCount = 77;
	dead->NextFreeNodeIndex = 5;
	Veins(6, 6, 0x30);
	Veins(7, 6, 0x05);
	Veins(10, 9, 0x30); // no monster's
	world.At(9, 9).Flags |= static_cast<unsigned>(CellFlag::Veinhole);
	VeinholeMonsterClass::InitVeinGrowthData(true);
	auto Fresh = [](VeinholeMonsterClass const * monster) {
		return monster->Nodes != nullptr && monster->Queue != nullptr && monster->Queue->Capacity == 200
			&& monster->Queue->Nodes != nullptr && monster->Queue->LMost != nullptr // the live one's node
			&& monster->CellIndexesWithVeins != nullptr;
	};
	Check("init: the live monster's data", Fresh(live) && live->Queue->Count == 1 && live->NextFreeNodeIndex == 1
		&& live->VeinCount == 1 && IsCell(&live->Nodes[0], 7, 6));
	Check("init: the dead monster's data, gathered by RecalculateSpread", dead->Nodes != nullptr && dead->Queue != nullptr
		&& dead->Queue->Capacity == 200 && dead->Queue->Count == 0 && dead->Queue->LMost == nullptr
		&& reinterpret_cast<std::uintptr_t>(dead->Queue->RMost) == ~std::uintptr_t{0} && dead->VeinCount == 0
		&& dead->NextFreeNodeIndex == 0 && dead->CellIndexesWithVeins != nullptr);
	Check("init: the shared map", VeinholeMonsterClass::SharedVeinMap != nullptr
		&& VeinholeMonsterClass::SharedVeinMap[Index(6, 6)] == 1 && VeinholeMonsterClass::SharedVeinMap[Index(7, 6)] == 1
		&& VeinholeMonsterClass::SharedVeinMap[Index(10, 9)] == 0);
	Check("init: an unclaimed vein loses its overlay", world.At(10, 9).OverlayTypeIndex == -1
		&& world.At(6, 6).OverlayTypeIndex == 0x7E && world.At(7, 6).OverlayTypeIndex == 0x7E);
	unsigned const flag = static_cast<unsigned>(CellFlag::Veinhole);
	Check("init: every flag is cleared again", (world.At(9, 9).Flags & flag) == 0 && (world.At(6, 6).Flags & flag) == 0
		&& (world.At(7, 6).Flags & flag) == 0);

	// Without a reset the data stays and is gathered again.
	PriorityQueueClass * const queue = live->Queue;
	unsigned char * const map = live->CellIndexesWithVeins;
	VeinholeMonsterClass::InitVeinGrowthData(false);
	Check("init: no reset keeps the blocks", live->Queue == queue && live->CellIndexesWithVeins == map
		&& live->Queue->Count == 1 && live->VeinCount == 1);

	// FreeGrowthData: all three blocks go.
	live->FreeGrowthData();
	Check("free: the growth data goes", live->Queue == nullptr && live->Nodes == nullptr
		&& live->CellIndexesWithVeins == nullptr && live->NextFreeNodeIndex == 0);
	world.Reset();
	delete live;
	delete dead;
}

void TestRecalculate()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	VeinholeMonsterClass * const monster = NewMonster(6, 6);
	GiveGrowthData(monster);
	monster->CellIndexesWithVeins[Index(6, 6)] = 1;
	monster->Recalculate();
	bool full = true;
	for (int y = 4; y <= 8; ++y) {
		for (int x = 4; x <= 8; ++x) {
			CellClass const & at = world.At(x, y);
			full = full && at.OverlayTypeIndex == 0x7E && at.OverlayData >= 0x30 && at.OverlayData <= 0x32;
		}
	}
	Check("recalculate: the 5 x 5 cells are full veins", full);
	Check("recalculate: an edge around them", world.At(9, 6).OverlayTypeIndex == 0x7E && world.At(9, 6).OverlayData < 0x30);
	Check("recalculate: dead", monster->IsDead);
	// RecalculateSpread over the monster's own map: the centre, key 1000.
	Check("recalculate: the spread gathered", monster->VeinCount == 1 && monster->Queue->Count == 1
		&& IsCell(monster->Queue->Nodes[1], 6, 6) && monster->Queue->Nodes[1]->Key == 1000.0f);
	world.Reset();
	delete monster;
}

// The state of the animation after one Update.
struct Anim
{
	int Current;
	int Next;
	int Index;
	int Change;
};

void Prepare(VeinholeMonsterClass * monster, Anim const & start, bool stateTimerRunning)
{
	monster->CurrentState = start.Current;
	monster->NextState = start.Next;
	monster->MonsterFrameIdx = start.Index;
	monster->MonsterFrameIdxChange = start.Change;
	monster->MonsterFrameToDraw = 99;
	monster->DontPuffGas = false;
	monster->IsDead = false;
	// The animation and vein timers run; the state timer as asked.
	monster->AnimationUpdatePeriod = 4;
	monster->UpdateAnimationFrameTimer.StartTime = Unsorted::CurrentFrame;
	monster->UpdateAnimationFrameTimer.TimeLeft = 100;
	monster->VeinTimer.StartTime = Unsorted::CurrentFrame;
	monster->VeinTimer.TimeLeft = 100;
	monster->UpdateStateTimer.StartTime = stateTimerRunning ? Unsorted::CurrentFrame : -1;
	monster->UpdateStateTimer.TimeLeft = stateTimerRunning ? 10 : 0;
}

bool Is(VeinholeMonsterClass const * monster, Anim const & end)
{
	return monster->CurrentState == end.Current && monster->NextState == end.Next && monster->MonsterFrameIdx == end.Index
		&& monster->MonsterFrameIdxChange == end.Change;
}

void TestUpdate()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	world.Rules.VeinholeGrowthRate = 50;
	world.Rules.VeinholeShrinkRate = 30;
	world.Scenario.VeinGrowthEnabled = false;
	Unsorted::CurrentFrame = 100;
	VeinholeMonsterClass * const monster = NewMonster(6, 6);
	GiveGrowthData(monster);

	// The animation step: the timer ran out 5 frames ago.
	Prepare(monster, Anim{3, 3, 3, 1}, true);
	monster->IsDead = true;
	monster->UpdateAnimationFrameTimer.StartTime = 90;
	monster->UpdateAnimationFrameTimer.TimeLeft = 5;
	monster->Update();
	Check("update: the animation steps", monster->MonsterFrameIdx == 4 && monster->IsAnimationUpToDate
		&& monster->UpdateAnimationFrameTimer.StartTime == 100 && monster->UpdateAnimationFrameTimer.TimeLeft == 4);
	monster->Update();
	Check("update: not before the timer runs out", monster->MonsterFrameIdx == 4 && !monster->IsAnimationUpToDate);
	monster->UpdateAnimationFrameTimer.TimeLeft = 0;
	monster->AnimationUpdatePeriod = 0;
	monster->Update();
	Check("update: nor without a period", monster->MonsterFrameIdx == 4 && !monster->IsAnimationUpToDate);

	// State 0, idle. A running state timer: hurt next (state 2 entered at
	// once, its first index 12 stepping down).
	Prepare(monster, Anim{0, 0, -1, 0}, true);
	monster->Update();
	Check("update: idle, hurt", Is(monster, Anim{2, 2, 12, -1}));
	Prepare(monster, Anim{0, 3, -1, 0}, true);
	monster->Update();
	Check("update: idle, dying stays dying", Is(monster, Anim{3, 3, 5, -1}));
	// Something within two cells: state 1.
	world.At(7, 8).FirstObject = monster;
	Prepare(monster, Anim{0, 0, -1, 0}, false);
	monster->Update();
	Check("update: idle, something near", Is(monster, Anim{1, 1, 3, -1}));
	world.At(7, 8).FirstObject = nullptr;
	// Nothing near: one chance in 250 to run backwards from index 7.
	unsigned const rare = SeedWhere([](int draw) { return Magnitude(draw) % 10000 < 30; });
	unsigned const usual = SeedWhere([](int draw) { return Magnitude(draw) % 10000 > 100; });
	world.Scenario.Random = Randomizer(rare);
	Prepare(monster, Anim{0, 0, -1, 0}, false);
	monster->Update();
	Check("update: idle, the rare run", Is(monster, Anim{0, 0, 7, -1}) && monster->MonsterFrameToDraw == 0);
	world.Scenario.Random = Randomizer(usual);
	Randomizer twin(usual);
	twin.Random();
	Prepare(monster, Anim{0, 0, -1, 5}, false);
	monster->Update();
	Check("update: idle, the usual case", Is(monster, Anim{0, 0, -1, 0}) && monster->MonsterFrameToDraw == 99
		&& world.Scenario.Random.Random() == twin.Random());

	// State 1, something near.
	Prepare(monster, Anim{1, 1, -1, -1}, true);
	monster->Update();
	Check("update: near, hurt", Is(monster, Anim{1, 2, 0, 1}) && monster->MonsterFrameToDraw == 3);
	Prepare(monster, Anim{1, 1, 4, -1}, false);
	monster->Update();
	Check("update: near, gone: idle again", Is(monster, Anim{0, 0, -1, 0}));
	world.At(5, 4).FirstObject = monster;
	Prepare(monster, Anim{1, 1, 2, -1}, false);
	monster->Update();
	Check("update: near, still near", Is(monster, Anim{1, 1, 2, -1}) && monster->MonsterFrameToDraw == 1);
	world.At(5, 4).FirstObject = nullptr;

	// State 2, hurt: index 5 (an 11 in the table) puffs gas once.
	int const types = ParticleTypeClass::Array.Count;
	world.Scenario.Random = Randomizer(7u);
	twin = Randomizer(7u);
	twin.RandomRanged(0, 0x7FFFFFFE);
	Prepare(monster, Anim{2, 2, 5, -1}, true);
	monster->Update();
	Check("update: hurt, gas", monster->DontPuffGas && Is(monster, Anim{2, 2, 5, -1}) && monster->MonsterFrameToDraw == 10);
	Check("update: the gas cloud's type is made", ParticleTypeClass::Array.Count == types + 1
		&& std::strcmp(ParticleTypeClass::Array.Items[types]->ID, "GasCloudM1") == 0);
	Check("update: its direction is drawn", world.Scenario.Random.Random() == twin.Random());
	world.Scenario.Random = Randomizer(7u);
	twin = Randomizer(7u);
	monster->Update();
	Check("update: not twice", monster->DontPuffGas && ParticleTypeClass::Array.Count == types + 1
		&& world.Scenario.Random.Random() == twin.Random());
	// Index 1 (an 8): no gas; the state timer is out: idle next.
	Prepare(monster, Anim{2, 2, 1, -1}, false);
	monster->DontPuffGas = true;
	monster->Update();
	Check("update: hurt, over", !monster->DontPuffGas && Is(monster, Anim{2, 0, 1, -1}) && monster->MonsterFrameToDraw == 7);
	// At index -1 one chance in ten to run backwards from 12.
	unsigned const tenth = RangedSeedWhere([](int draw) { return draw < 0x7FFFFFFE / 20; });
	world.Scenario.Random = Randomizer(tenth);
	Prepare(monster, Anim{2, 2, -1, 0}, true);
	monster->Update();
	Check("update: hurt, the run backwards", Is(monster, Anim{2, 2, 12, -1}) && monster->MonsterFrameToDraw == 0);
	delete ParticleTypeClass::Array.Items[types];

	// State 3, dying: the crater turns to veins.
	world.Reset();
	Prepare(monster, Anim{3, 3, -1, 0}, true);
	monster->Update();
	Check("update: dying, dead", monster->IsDead && world.At(6, 6).OverlayTypeIndex == 0x7E
		&& monster->MonsterFrameIdxChange == 0);

	// The vein timer: a live monster grows (here VeinGrowthEnabled is off)
	// and waits VeinholeGrowthRate frames.
	world.Reset();
	Prepare(monster, Anim{0, 0, 3, 0}, true);
	monster->VeinTimer.TimeLeft = 0;
	monster->Update();
	Check("update: the growth timer", monster->VeinTimer.StartTime == 100 && monster->VeinTimer.TimeLeft == 50);
	// A dead one shrinks (one step here) and waits VeinholeShrinkRate.
	monster->Queue->Clear();
	Veins(9, 9, 0x31);
	SetNode(monster->Nodes[0], 9, 9, 1.0f);
	monster->Queue->Insert(&monster->Nodes[0]);
	unsigned const shrinkOne = SeedWhere([](int draw) { return Magnitude(draw) % 4 == 0; });
	world.Scenario.Random = Randomizer(shrinkOne);
	Prepare(monster, Anim{0, 0, 3, 0}, true);
	monster->IsDead = true;
	monster->VeinTimer.TimeLeft = 0;
	monster->Update();
	Check("update: dead, the shrink step", world.At(9, 9).OverlayTypeIndex == -1 && monster->Queue->Count == 0
		&& monster->VeinTimer.StartTime == 100 && monster->VeinTimer.TimeLeft == 30);

	world.Reset();
	delete monster;
}

void TestDraw()
{
	// CC_Draw_Shape (0x4AED70) is converted and draws for real: the spy
	// (tests/w12u_shapespy.h) reads the calls back from its screen, its
	// palette's blitters and its sprite (of no size, so a centred point
	// stays where it is: the first monster's is at the screen's left edge).
	world.Reset();
	ShapeSpy::Spy spy;
	ShapeSpy::Palette spyPalette;
	ShapeSpy::Sprite sprite(0, 0, 8);
	spy.Watch(sprite);
	static HouseClass player;
	static ColorScheme scheme;
	ColorScheme * schemes[1] = {&scheme};
	LentArray<ColorScheme *> lentSchemes(ColorScheme::Array, schemes, 1);
	LightConvertClass * const palette = spyPalette.Get();
	scheme.LightConvert = palette;
	player.ColorSchemeIndex = 0;
	HouseClass::CurrentPlayer = &player;
	SHPStruct * const picture = sprite.Get();
	VeinholeMonsterClass::Image = picture;
	world.Tactical.SelectableCount = 0;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};

	VeinholeMonsterClass * const first = NewMonster(6, 6);
	VeinholeMonsterClass * const second = NewMonster(8, 7);
	first->MonsterFrameToDraw = 4;
	second->MonsterFrameToDraw = 6;
	world.At(6, 6).Level = 2;
	world.At(6, 6).Intensity_Terrain = 0xFFF0; // read as a signed word: -16
	world.At(8, 7).Intensity_Terrain = 0x0123;
	world.At(8, 7).Flags |= static_cast<unsigned>(CellFlag::Fogged);

	spy.Clear();
	first->IsDead = true;
	first->DrawIt();
	Check("draw: a dead monster is not drawn", spy.Count() == 0 && world.Tactical.SelectableCount == 0);
	first->IsDead = false;

	VeinholeMonsterClass::DrawAll();
	std::vector<ShapeSpy::Drawn> const shapes = spy.Draws();
	Check("draw all: last first", shapes.size() == 2 && shapes[0].Frame == 0 && shapes[1].Frame == 4);
	CoordStruct const centre{6 * 256 + 128, 6 * 256 + 128, 0};
	Point2D point{0, 0};
	world.Tactical.CoordsToClient(&centre, &point);
	point.Y += -0x3A - 30;
	if (shapes.size() == 2) {
		ShapeSpy::Drawn const & draw = shapes[1];
		Check("draw: the picture through the player's palette onto the temporary surface", draw.Target == DSurface::Temp
			&& draw.Convert == palette && draw.Shape == picture);
		Check("draw: lifted by the level", draw.Where.X == point.X && draw.Where.Y == point.Y);
		// The rest: within ViewBounds (its corner the origin), flags 0x2E00,
		// no remap, depth -0x11 - 30 on the Ground gradient, the cell's
		// light, no tint, no depth shape.
		Check("draw: the rest of the call", draw.Entry == spyPalette.EntryFor(0x2E00) && draw.Remap == nullptr
			&& draw.Depth == ShapeSpy::Spy::DepthAt(draw.Pixel.Y, -0x11 - 30, 0) && draw.Brightness == -16
			&& draw.Tint == 0 && draw.Column == 0 && draw.Length == 1);
		Check("draw: under fog, frame 0", shapes[0].Frame == 0 && shapes[0].Brightness == 0x123);
	}
	Check("draw: both entered as selectable, the first one's point on the map",
		world.Tactical.SelectableCount == 2 && TacticalClass::TacticalSelectables[0].Object == second
		&& TacticalClass::TacticalSelectables[1].Object == first && TacticalClass::TacticalSelectables[1].X == point.X
		&& TacticalClass::TacticalSelectables[1].Y == DSurface::ViewBounds.Y + 0x3A + point.Y);
	// Within ViewBounds: with an empty one nothing is drawn.
	spy.Clear();
	world.Tactical.SelectableCount = 0;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 0};
	first->DrawIt();
	Check("draw: cut to ViewBounds", spy.Count() == 0);
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};

	world.Tactical.SelectableCount = 0;
	scheme.LightConvert = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	VeinholeMonsterClass::Image = nullptr;
	world.Reset();
	delete first;
	delete second;
}

void TestTheater()
{
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	Check("theater: the first theater is temperate", std::strcmp(Theater::Array[0].Extension, "TEM") == 0);
	std::FILE * const file = std::fopen("VEINHOLE.TEM", "wb");
	if (file != nullptr) {
		std::fwrite("w12a", 1, 4, file);
		std::fclose(file);
	}
	VeinholeMonsterClass::TheaterInit(0);
	Check("theater: VEINHOLE.TEM is the picture", VeinholeMonsterClass::Image != nullptr
		&& std::memcmp(VeinholeMonsterClass::Image, "w12a", 4) == 0);
	std::remove("VEINHOLE.TEM");
	VeinholeMonsterClass::TheaterInit(1);
	Check("theater: no picture for another theater", VeinholeMonsterClass::Image == nullptr);
	VeinholeMonsterClass::Image = nullptr;
	MixFileClass::CacheRoot = savedRoot;
}

void TestDestructor()
{
	world.Reset();
	World::Forget();
	world.Rules.MaxVeinholeGrowth = 200;
	VeinholeMonsterClass * const monster = NewMonster(6, 6);
	GiveGrowthData(monster);
	Veins(5, 5, 0x30);
	Veins(8, 8, 0x05);
	world.At(4, 6).OverlayTypeIndex = 0x10; // not veins
	world.At(9, 6).OverlayTypeIndex = 0x7E; // outside the 5 x 5 cells
	Mark(monster, 6, 6);
	Mark(monster, 9, 6);
	monster->Health = 1;
	int const before = VeinholeMonsterClass::Array.Count;
	delete monster;
	Check("destructor: the veins around go", world.At(5, 5).OverlayTypeIndex == -1 && world.At(5, 5).OverlayData == 0
		&& world.At(8, 8).OverlayTypeIndex == -1 && World::RadarHas(5, 5) && World::RadarHas(8, 8)
		&& World::RadarCount() == 2);
	Check("destructor: other overlays and cells stay", world.At(4, 6).OverlayTypeIndex == 0x10
		&& world.At(9, 6).OverlayTypeIndex == 0x7E);
	Check("destructor: the shared map is cleared around", VeinholeMonsterClass::SharedVeinMap[Index(6, 6)] == 0
		&& VeinholeMonsterClass::SharedVeinMap[Index(9, 6)] == 1);
	Check("destructor: out of the array", VeinholeMonsterClass::Array.Count == before - 1);
	world.Reset();
}

// A stream over a byte vector; call number FailAt (reads and writes
// counted from 1) fails with E_FAIL and moves nothing.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Calls == FailAt) {
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (++Calls == FailAt) {
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		return static_cast<unsigned>(Bytes[at]) | static_cast<unsigned>(Bytes[at + 1]) << 8
			| static_cast<unsigned>(Bytes[at + 2]) << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Calls = 0;
	int FailAt = 0;
};

unsigned Low32(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

unsigned FloatBits(float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, 4);
	return bits;
}

bool Announced(unsigned id, void const * object)
{
	DynamicVectorClass<SwizzlePointerClass> const & announced = SwizzleManagerClass::Instance.Swizzles_New;
	for (int i = 0; i < announced.Count; ++i) {
		if (announced.Items[i].ID == id && announced.Items[i].Pointer == object) {
			return true;
		}
	}
	return false;
}

void TestSaveLoad()
{
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 4;
	Unsorted::CurrentFrame = 100;
	SwizzleManagerClass::Instance.Reset();
	int const size = SurfaceDataCount();
	CheckIs("save: the test map's surface size", size, 120);

	// A monster with every field of its own set.
	VeinholeMonsterClass * const saved = NewMonster(6, 6);
	GiveGrowthData(saved);
	VeinholeMonsterClass::SharedVeinMap[3] = 1;
	VeinholeMonsterClass::SharedVeinMap[50] = 1;
	saved->CellIndexesWithVeins[29] = 1;
	saved->CellIndexesWithVeins[7] = 1;
	saved->UniqueID = 0x1234;
	saved->Health = 300;
	saved->NextFreeNodeIndex = 2;
	saved->VeinTimer.StartTime = 70;
	saved->VeinTimer.TimeLeft = 50;
	saved->CurrentState = 1;
	saved->NextState = 2;
	saved->MonsterFrameIdx = 3;
	saved->IsAnimationUpToDate = true;
	saved->UpdateAnimationFrameTimer.StartTime = 90;
	saved->UpdateAnimationFrameTimer.TimeLeft = 4;
	saved->AnimationUpdatePeriod = 4;
	saved->MonsterFrameIdxChange = -1;
	saved->UpdateStateTimer.StartTime = 80;
	saved->UpdateStateTimer.TimeLeft = 120;
	saved->MonsterFrameToDraw = 5;
	saved->DontPuffGas = true;
	saved->VeinCount = 9;
	PriorityQueueNode * const nodes = saved->Nodes;
	SetNode(nodes[0], 6, 5, 3.0f);
	SetNode(nodes[1], 7, 6, 1.0f);
	saved->Queue->Insert(&nodes[0]);
	saved->Queue->Insert(&nodes[1]);
	Check("save: the heap as built", saved->Queue->Nodes[1] == &nodes[1] && saved->Queue->Nodes[2] == &nodes[0]);

	MemStream out;
	Check("save: done", VeinholeMonsterClass::SaveVector(&out));
	// count, shared map, address, image, vein map, nodes, Count,
	// Capacity, four entries.
	std::size_t const image = 4 + 120 + 4;
	std::size_t const veins = image + 0x108;
	std::size_t const block = veins + 120;
	std::size_t const heap = block + 32;
	CheckIs("save: the length", static_cast<long long>(out.Bytes.size()), static_cast<long long>(heap + 8 + 16));
	// An empty entry is saved as the index of the null address.
	unsigned const empty = static_cast<unsigned>(static_cast<int>(0u - Low32(nodes)) >> 3);
	if (out.Bytes.size() == heap + 24) {
		Check("save: the count and the shared map", out.Word(0) == 1 && out.Bytes[4 + 3] == 1 && out.Bytes[4 + 50] == 1
			&& out.Bytes[4 + 4] == 0);
		Check("save: the address", out.Word(image - 4) == Low32(saved));
		Check("save: the image", out.Word(image + 0x10) == 0x1234 && out.Word(image + 0x6C) == 300
			&& out.Word(image + 0xAC) == 2 && out.Word(image + 0xB0) == Low32(saved->Queue) && out.Word(image + 0xB4) == Low32(nodes)
			&& out.Word(image + 0xB8) == 70 && out.Word(image + 0xC0) == 50
			&& out.Word(image + 0xC4) == Low32(saved->CellIndexesWithVeins) && out.Word(image + 0xC8) == 1
			&& out.Word(image + 0xCC) == 2 && out.Word(image + 0xD0) == 3 && out.Bytes[image + 0xD4] == 1
			&& out.Word(image + 0xD8) == 90 && out.Word(image + 0xE0) == 4 && out.Word(image + 0xE4) == 4
			&& out.Word(image + 0xE8) == 0xFFFFFFFFu && out.Word(image + 0xEC) == 80 && out.Word(image + 0xF4) == 120
			&& out.Word(image + 0xF8) == (6u | 6u << 16) && out.Word(image + 0xFC) == 5 && out.Bytes[image + 0x100] == 0
			&& out.Bytes[image + 0x101] == 1 && out.Word(image + 0x104) == 9);
		Check("save: the vein map", out.Bytes[veins + 29] == 1 && out.Bytes[veins + 7] == 1 && out.Bytes[veins + 28] == 0);
		Check("save: the nodes", out.Word(block) == (6u | 5u << 16) && out.Word(block + 4) == FloatBits(3.0f)
			&& out.Word(block + 8) == (7u | 6u << 16) && out.Word(block + 12) == FloatBits(1.0f));
		Check("save: the heap, entries 0 to Capacity - 1 as indices", out.Word(heap) == 2 && out.Word(heap + 4) == 4
			&& out.Word(heap + 8) == empty && out.Word(heap + 12) == 1 && out.Word(heap + 16) == 0
			&& out.Word(heap + 20) == empty);
	}

	// Loading it back: the monster there is deleted, a new one is made.
	unsigned char * const oldShared = VeinholeMonsterClass::SharedVeinMap;
	MemStream in;
	in.Bytes = out.Bytes;
	Unsorted::CurrentFrame = 140;
	Check("load: done", VeinholeMonsterClass::LoadVector(&in) && in.Position == in.Bytes.size());
	Check("load: one monster, a new one", VeinholeMonsterClass::Array.Count == 1
		&& VeinholeMonsterClass::Array.Items[0] != nullptr);
	if (VeinholeMonsterClass::Array.Count == 1) {
		VeinholeMonsterClass * const loaded = VeinholeMonsterClass::Array.Items[0];
		Check("load: the fields of the image", loaded->UniqueID == 0x1234 && loaded->Health == 300
			&& loaded->NextFreeNodeIndex == 2 && loaded->CurrentState == 1 && loaded->NextState == 2
			&& loaded->MonsterFrameIdx == 3 && loaded->IsAnimationUpToDate && loaded->UpdateAnimationFrameTimer.StartTime == 90
			&& loaded->UpdateAnimationFrameTimer.TimeLeft == 4 && loaded->AnimationUpdatePeriod == 4
			&& loaded->MonsterFrameIdxChange == -1 && loaded->UpdateStateTimer.StartTime == 80
			&& loaded->UpdateStateTimer.TimeLeft == 120 && loaded->Position.X == 6 && loaded->Position.Y == 6
			&& loaded->MonsterFrameToDraw == 5 && !loaded->IsDead && loaded->DontPuffGas && loaded->VeinCount == 9);
		Check("load: the loading constructor's timer wins", loaded->VeinTimer.StartTime == 140 && loaded->VeinTimer.TimeLeft == 0);
		Check("load: the vein map", loaded->CellIndexesWithVeins != nullptr && loaded->CellIndexesWithVeins[29] == 1
			&& loaded->CellIndexesWithVeins[7] == 1 && loaded->CellIndexesWithVeins[28] == 0);
		PriorityQueueNode const * const block2 = loaded->Nodes;
		PriorityQueueClass const * const queue = loaded->Queue;
		Check("load: the nodes", block2 != nullptr && IsCell(&block2[0], 6, 5) && block2[0].Key == 3.0f
			&& IsCell(&block2[1], 7, 6) && block2[1].Key == 1.0f);
		// Entries 0 and 3 were empty when saved: the executable points them
		// at the node of the index read, outside the new block (nothing
		// reads them); FIX VeinholeLoadNodeIndexBound makes them null.
		PriorityQueueNode const * unused = Fixes::Enabled ? nullptr
			: reinterpret_cast<PriorityQueueNode const *>(reinterpret_cast<std::uintptr_t>(block2)
				+ static_cast<std::uintptr_t>(static_cast<std::intptr_t>(static_cast<int>(empty)) * 8));
		Check("load: the heap over the new nodes", queue != nullptr && queue->Count == 2 && queue->Capacity == 4
			&& queue->Nodes[0] == unused && queue->Nodes[1] == &block2[1] && queue->Nodes[2] == &block2[0]
			&& queue->Nodes[3] == unused && queue->Nodes[4] == nullptr && queue->LMost == nullptr
			&& reinterpret_cast<std::uintptr_t>(queue->RMost) == ~std::uintptr_t{0});
		Check("load: a new shared map, read", VeinholeMonsterClass::SharedVeinMap != oldShared
			&& VeinholeMonsterClass::SharedVeinMap[3] == 1 && VeinholeMonsterClass::SharedVeinMap[50] == 1
			&& VeinholeMonsterClass::SharedVeinMap[4] == 0);
		Check("load: announced under the old address", Announced(Low32(saved), loaded));
		Check("load: in TargetIndex under its id", TargetIndex.Is_Present(0x1234) && TargetIndex[0x1234] == loaded);
	}
	// The block of the deleted monster's shared map is not given back.
	::operator delete(oldShared);
	SwizzleManagerClass::Instance.Reset();

	// A damaged save: live entry 1 names node 99, outside the 4 nodes. The
	// executable points it there unchecked (a wild node once the heap is
	// used); FIX VeinholeLoadNodeIndexBound makes it null and empties the
	// heap.
	{
		MemStream damaged;
		damaged.Bytes = out.Bytes;
		if (damaged.Bytes.size() == heap + 24) {
			damaged.Bytes[heap + 12] = 99;
			damaged.Bytes[heap + 13] = 0;
			damaged.Bytes[heap + 14] = 0;
			damaged.Bytes[heap + 15] = 0;
		}
		unsigned char * const shared = VeinholeMonsterClass::SharedVeinMap;
		bool const done = VeinholeMonsterClass::LoadVector(&damaged);
		::operator delete(shared);
		Check("load, a live entry outside the nodes: done", done && VeinholeMonsterClass::Array.Count == 1);
		if (VeinholeMonsterClass::Array.Count == 1) {
			VeinholeMonsterClass const * const loaded = VeinholeMonsterClass::Array.Items[0];
			PriorityQueueNode const * const block3 = loaded->Nodes;
			PriorityQueueClass const * const queue = loaded->Queue;
			PriorityQueueNode const * const wild = reinterpret_cast<PriorityQueueNode const *>(
				reinterpret_cast<std::uintptr_t>(block3) + 99 * 8);
			if constexpr (Fixes::Enabled) {
				Check("load, a live entry outside the nodes: null, the heap emptied", queue != nullptr
					&& queue->Count == 0 && queue->Nodes[1] == nullptr && queue->Nodes[2] == &block3[0]);
			} else {
				Check("load, a live entry outside the nodes: pointed past the nodes", queue != nullptr
					&& queue->Count == 2 && queue->Nodes[1] == wild && queue->Nodes[2] == &block3[0]);
			}
		}
		SwizzleManagerClass::Instance.Reset();
	}

	// A failed read stops the load there.
	for (int fail = 1; fail <= 6; ++fail) {
		MemStream broken;
		broken.Bytes = out.Bytes;
		broken.FailAt = fail;
		unsigned char * const shared = VeinholeMonsterClass::SharedVeinMap;
		int const announced = SwizzleManagerClass::Instance.Swizzles_New.Count;
		bool const done = VeinholeMonsterClass::LoadVector(&broken);
		bool const replaced = VeinholeMonsterClass::SharedVeinMap != shared;
		if (replaced) {
			::operator delete(shared);
		}
		int const count = VeinholeMonsterClass::Array.Count;
		bool const added = SwizzleManagerClass::Instance.Swizzles_New.Count == announced + 1;
		char what[64];
		std::snprintf(what, sizeof(what), "load: read %d fails", fail);
		// 1 the count, 2 the shared map, 3 the address, 4 the image, 5
		// the vein map, 6 the nodes.
		Check(what, !done && replaced == (fail >= 2) && added == (fail >= 4) && count == (fail >= 5 ? 1 : 0)
			&& !TargetIndex.Is_Present(0x1234));
		SwizzleManagerClass::Instance.Reset();
	}
	// (Read 4 failed with an unconstructed block announced: the original
	// leaks it too.)
	VeinholeMonsterClass::DeleteAll();

	// Two monsters; a failed write in the heap part moves on to the next.
	VeinholeMonsterClass * const first = NewMonster(6, 6);
	GiveGrowthData(first);
	VeinholeMonsterClass * const second = NewMonster(9, 9);
	GiveGrowthData(second);
	std::size_t const whole = 4 + 0x108 + 120 + 32;
	for (int fail = 1; fail <= 10; ++fail) {
		MemStream partial;
		partial.FailAt = fail;
		bool const done = VeinholeMonsterClass::SaveVector(&partial);
		std::size_t expected = 0;
		bool answer = true;
		switch (fail) {
		case 1: expected = 0; answer = false; break;            // the count
		case 2: expected = 4; answer = false; break;            // the shared map
		case 3: expected = 124; answer = false; break;          // the address
		case 4: expected = 128; answer = false; break;          // the image
		case 5: expected = 128 + 0x108; answer = false; break;  // the vein map
		case 6: expected = 124 + 4 + 0x108 + 120; answer = false; break; // the nodes
		case 7: expected = 124 + whole + whole + 24; break;     // the heap's Count: the rest of it skipped
		case 8: expected = 124 + whole + 4 + whole + 24; break; // Capacity
		case 9: expected = 124 + whole + 8 + whole + 24; break; // the first entry
		default: expected = 124 + whole + 8 + 4 + whole + 24; break; // the second entry
		}
		char what[64];
		std::snprintf(what, sizeof(what), "save: write %d fails", fail);
		Check(what, done == answer && partial.Bytes.size() == expected);
	}
	VeinholeMonsterClass::DeleteAll();
	world.Reset();
	world.Rules.MaxVeinholeGrowth = 200;
	Unsorted::CurrentFrame = 100;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		// The overlay decides the ground by itself, so that
		// RecalcAttributes needs no tile.
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	overlays[0x7E].IsVeins = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);

	TestHeap();
	TestSelectable();
	TestParticleType();
	TestRemoveFrom();
	TestGrowth();
	TestCellVector();
	TestInit();
	TestRecalculate();
	TestUpdate();
	TestDraw();
	TestTheater();
	TestDestructor();
	TestSaveLoad();
	Check("every monster is gone", VeinholeMonsterClass::Array.Count == 0);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
