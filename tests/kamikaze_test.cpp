// VERIFIES 0x54E260 (Kamikaze::Kamikaze, the static initializer of Instance)
// VERIFIES 0x54E690 (Kamikaze::~Kamikaze)
// VERIFIES 0x54E4D0 (Kamikaze::Update)
// VERIFIES 0x54E590 (Kamikaze::Remove)
// VERIFIES 0x54E6F0 (Kamikaze::Clear)
// Expected values by hand from the disassembly: the timer arithmetic, the
// facing-to-direction rounding ((raw >> 12) + 1 >> 1 & 7) and the adjacent
// cell table. Freed blocks are counted through the replaced global
// operator new and delete below.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "kamikaze/kamikaze.h"
#include "map/mapclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

namespace {

long liveBlocks = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++liveBlocks;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++liveBlocks;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--liveBlocks;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

Kamikaze::KamikazeControl * Node(AircraftClass * aircraft, CellClass * cell)
{
	return new Kamikaze::KamikazeControl{aircraft, cell};
}

void Constructor()
{
	// The executable's own instance was built at frame 0.
	Check("Instance: started at frame 0 for 100 frames",
		Kamikaze::Instance.UpdateTimer.StartTime == 0 && Kamikaze::Instance.UpdateTimer.TimeLeft == 100);
	Check("Instance: an empty list", Kamikaze::Instance.Nodes.Count == 0 && Kamikaze::Instance.Nodes.Capacity == 0
		&& Kamikaze::Instance.Nodes.Items == nullptr && Kamikaze::Instance.Nodes.CapacityIncrement == 10);

	Unsorted::CurrentFrame = 500;
	Kamikaze list;
	Check("constructor: the timer starts at the current frame", list.UpdateTimer.StartTime == 500);
	Check("constructor: for 100 frames", list.UpdateTimer.TimeLeft == 100);
	Check("constructor: an empty list", list.Nodes.Count == 0 && list.Nodes.Capacity == 0 && list.Nodes.Items == nullptr
		&& !list.Nodes.IsAllocated && list.Nodes.CapacityIncrement == 10);
	Unsorted::CurrentFrame = 0;
}

void Update()
{
	TechnoArrayGuard guard;
	Board board;
	CellClass & target = board.Put(40, 41);
	CellClass & home = board.Put(10, 12);
	CellClass & north = board.Put(10, 11);
	CellClass & northEast = board.Put(11, 11);
	CellClass & east = board.Put(11, 12);
	CellClass & northWest = board.Put(9, 11);

	FakeAircraft aimed;
	aimed.Ammo = 5;
	FakeAircraft loose;
	loose.Ammo = 0;
	loose.Location = CoordStruct{10 * 256 + 17, 12 * 256 + 250, 300};
	// ROT 0: Current() answers the desired facing.
	loose.PrimaryFacing.DesiredFacing.Raw = 0x4000;

	Unsorted::CurrentFrame = 500;
	Kamikaze list;
	list.Nodes.AddItem(Node(&aimed, &target));
	list.Nodes.AddItem(Node(&loose, nullptr));

	// 99 of the 100 frames gone: not yet.
	Unsorted::CurrentFrame = 599;
	list.Update();
	Check("not due: nothing told", aimed.TargetsSet == 0 && loose.TargetsSet == 0 && aimed.Ammo == 5 && loose.Ammo == 0);
	Check("not due: the timer is kept", list.UpdateTimer.StartTime == 500 && list.UpdateTimer.TimeLeft == 100);

	// Due at frame 600.
	Unsorted::CurrentFrame = 600;
	list.Update();
	Check("due: the timer restarts for 30 frames", list.UpdateTimer.StartTime == 600 && list.UpdateTimer.TimeLeft == 30);
	Check("due: one round each", aimed.Ammo == 1 && loose.Ammo == 1);
	Check("due: the node's cell is the target", aimed.TargetsSet == 1 && aimed.LastTargetSet == &target);
	Check("due: sent to attack", aimed.QueuedMission == Mission::Attack && loose.QueuedMission == Mission::Attack);
	// Facing 0x4000: (4 + 1) >> 1 = 2, east of cell (10, 12).
	Check("no cell: the neighbour it faces (east)", loose.TargetsSet == 1 && loose.LastTargetSet == &east);
	Check("no cell: the node keeps none", list.Nodes.Items[1]->Cell == nullptr && list.Nodes.Items[0]->Cell == &target);

	// 29 frames later nothing; at 30 again.
	Unsorted::CurrentFrame = 629;
	list.Update();
	Check("29 frames on: nothing", aimed.TargetsSet == 1 && loose.TargetsSet == 1);

	struct Case { unsigned short raw; CellClass * expected; char const * what; };
	Case const cases[] = {
		{0x0000, &north, "facing 0x0000 is north"},
		{0x0FFF, &north, "facing 0x0FFF is still north"},
		{0x1000, &northEast, "facing 0x1000 rounds to north-east"},
		{0x2FFF, &northEast, "facing 0x2FFF is north-east"},
		{0x3000, &east, "facing 0x3000 rounds to east"},
		{0xE000, &northWest, "facing 0xE000 is north-west"},
		{0xEFFF, &northWest, "facing 0xEFFF is north-west"},
		{0xF000, &north, "facing 0xF000 wraps to north"},
	};
	int frame = 630;
	int told = 1;
	for (Case const & c : cases) {
		loose.PrimaryFacing.DesiredFacing.Raw = c.raw;
		Unsorted::CurrentFrame = frame;
		list.Update();
		++told;
		Check(c.what, loose.TargetsSet == told && loose.LastTargetSet == c.expected);
		frame += 30;
	}
	(void)home;

	// A stopped timer counts as its whole time left.
	list.UpdateTimer.StartTime = -1;
	list.UpdateTimer.TimeLeft = 5;
	list.Update();
	Check("stopped with time left: nothing", loose.TargetsSet == told && list.UpdateTimer.StartTime == -1);
	list.UpdateTimer.TimeLeft = 0;
	Unsorted::CurrentFrame = 2000;
	list.Update();
	Check("stopped with none left: runs", loose.TargetsSet == told + 1 && list.UpdateTimer.StartTime == 2000
		&& list.UpdateTimer.TimeLeft == 30);

	// An empty list still restarts the timer.
	Kamikaze empty;
	Unsorted::CurrentFrame = 2100;
	empty.Update();
	Check("empty list: the timer restarts", empty.UpdateTimer.StartTime == 2100 && empty.UpdateTimer.TimeLeft == 30);
	Unsorted::CurrentFrame = 0;
}

void Remove()
{
	TechnoArrayGuard guard;
	Board board;
	CellClass & target = board.Put(40, 41);
	CellClass & onMap = board.Put(20, 21);
	FakeAircraft a;
	FakeAircraft b;
	FakeAircraft c;
	FakeAircraft stranger;

	Kamikaze list;
	list.Nodes.AddItem(Node(&a, &target));
	list.Nodes.AddItem(Node(&b, nullptr));
	list.Nodes.AddItem(Node(&c, &target));
	list.Nodes.AddItem(Node(&b, &target));
	Kamikaze::KamikazeControl * const first = list.Nodes.Items[0];
	Kamikaze::KamikazeControl * const second = list.Nodes.Items[1];
	Kamikaze::KamikazeControl * const third = list.Nodes.Items[2];

	long const before = liveBlocks;
	list.Remove(&stranger);
	Check("unknown object: nothing removed", list.Nodes.Count == 4 && liveBlocks == before);

	// b has two nodes: only the last goes.
	list.Remove(&b);
	Check("an aircraft's last node is removed", list.Nodes.Count == 3 && list.Nodes.Items[0] == first
		&& list.Nodes.Items[1] == second && list.Nodes.Items[2] == third);
	Check("the node is freed", liveBlocks == before - 1);
	list.Remove(&b);
	Check("then its other node, the gap closed", list.Nodes.Count == 2 && list.Nodes.Items[0] == first
		&& list.Nodes.Items[1] == third);
	Check("freed as well", liveBlocks == before - 2);
	Check("nobody was re-aimed", a.TargetsSet == 0 && c.TargetsSet == 0);

	// The object is a node's target: a cell object that is not the map's
	// cell at its place. The last such node is aimed at the map's cell
	// there (leptons 20 * 256 + 128, 21 * 256 + 128 -> cell 20, 21).
	CellClass stray;
	stray.MapCoords = CellStruct{20, 21};
	first->Cell = &stray;
	third->Cell = &stray;
	list.Remove(&stray);
	Check("target: the last node is re-aimed at the cell under it", third->Cell == &onMap && c.TargetsSet == 1
		&& c.LastTargetSet == &onMap && c.QueuedMission == Mission::Attack);
	Check("target: earlier nodes are left", first->Cell == &stray && a.TargetsSet == 0);
	Check("target: nothing removed", list.Nodes.Count == 2 && liveBlocks == before - 2);
	list.Remove(&stray);
	Check("target: the next call reaches the earlier node", first->Cell == &onMap && a.TargetsSet == 1
		&& a.LastTargetSet == &onMap);

	// An empty list takes any pointer.
	Kamikaze empty;
	empty.Remove(&a);
	empty.Remove(nullptr);
	Check("empty list: nothing happens", empty.Nodes.Count == 0);
}

void ClearAndDestroy()
{
	TechnoArrayGuard guard;
	FakeAircraft a;
	long const before = liveBlocks;
	{
		Kamikaze list;
		list.Nodes.AddItem(Node(&a, nullptr));
		list.Nodes.AddItem(Node(&a, nullptr));
		list.Nodes.AddItem(Node(&a, nullptr));
		// Three nodes and the list's block of ten.
		Check("three nodes and one block", liveBlocks == before + 4 && list.Nodes.Capacity == 10);
		Unsorted::CurrentFrame = 77;
		list.Clear();
		Check("Clear: no nodes", list.Nodes.Count == 0);
		Check("Clear: the capacity is allocated again", list.Nodes.Capacity == 10 && list.Nodes.Items != nullptr
			&& list.Nodes.IsAllocated);
		Check("Clear: the nodes are freed", liveBlocks == before + 1);
		Check("Clear: due next frame", list.UpdateTimer.StartTime == 77 && list.UpdateTimer.TimeLeft == 1);
		Check("Clear: the aircraft are not told", a.TargetsSet == 0);

		// With nothing ever added the list stays without a block.
		Kamikaze empty;
		empty.Clear();
		Check("Clear on an empty list", empty.Nodes.Count == 0 && empty.Nodes.Capacity == 0 && empty.Nodes.Items == nullptr
			&& liveBlocks == before + 1);

		list.Nodes.AddItem(Node(&a, nullptr));
		list.Nodes.AddItem(Node(&a, nullptr));
		Check("two more nodes", liveBlocks == before + 3);
	}
	// The destructor frees the nodes and the list's block.
	Check("destructor: everything is freed", liveBlocks == before);
	Unsorted::CurrentFrame = 0;
}

} // namespace

int main()
{
	Constructor();
	Update();
	Remove();
	ClearAndDestroy();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
