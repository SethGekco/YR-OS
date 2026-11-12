// The map lets go of its cells (wave 11b, middle range).
// VERIFIES 0x565B00 (MapClass::DestructCells)
//
// Expected values by hand from the disassembly. CellClass's deleting
// destructor (0x487E80) is real since wave 12a: the cells are made with
// new, and a cell class of the test's own records, from its destructor,
// which cell went and what the cells' two cleared pointers held then.
#include "cell/cellclass.h"
#include "map/mapclass.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Deletion
{
	int Id;
	bool AllCleared; // every live cell's +0x2C and +0x30 were null by then
};

std::vector<Deletion> deletions;

// The cells alive, for the check above.
struct Watched;
std::vector<Watched *> live;

struct Watched : CellClass
{
	explicit Watched(int id) : Id(id) { live.push_back(this); }
	~Watched() override
	{
		bool cleared = true;
		for (Watched const * cell : live) {
			cleared = cleared && cell->BridgeOwnerCell == nullptr && cell->unknown_30 == nullptr;
		}
		deletions.push_back(Deletion{Id, cleared});
		for (std::size_t i = 0; i < live.size(); ++i) {
			if (live[i] == this) {
				live.erase(live.begin() + static_cast<std::ptrdiff_t>(i));
				break;
			}
		}
	}
	int Id;
};

// The map's vector, put back at the end.
struct SavedCells
{
	SavedCells()
		: Items(MapClass::Instance.Cells.Items), Capacity(MapClass::Instance.Cells.Capacity),
		  Allocated(MapClass::Instance.Cells.IsAllocated)
	{
	}
	~SavedCells()
	{
		MapClass::Instance.Cells.Items = Items;
		MapClass::Instance.Cells.Capacity = Capacity;
		MapClass::Instance.Cells.IsAllocated = Allocated;
	}
	CellClass ** Items;
	int Capacity;
	bool Allocated;
};

void TestDestruct()
{
	SavedCells saved;
	Watched * const cells[3] = {new Watched(0), new Watched(1), new Watched(2)};
	AbstractClass * const marker = reinterpret_cast<AbstractClass *>(static_cast<std::uintptr_t>(0x3030));
	for (Watched * cell : cells) {
		cell->BridgeOwnerCell = cells[0];
		cell->unknown_30 = marker;
	}
	CellClass * slots[8] = {nullptr, cells[0], nullptr, nullptr, cells[1], nullptr, nullptr, cells[2]};

	// Room for fewer than 0x40000: the cells go, then the vector grows
	// and is cleared.
	MapClass::Instance.Cells.Items = slots;
	MapClass::Instance.Cells.Capacity = 8;
	MapClass::Instance.Cells.IsAllocated = false;
	MapClass::Instance.DestructCells();
	Check("destruct: each cell deleted once, in order", deletions.size() == 3 && deletions[0].Id == 0
		&& deletions[1].Id == 1 && deletions[2].Id == 2 && live.empty());
	Check("destruct: the pointers cleared before the first deletion", deletions.size() == 3 && deletions[0].AllCleared);
	bool slotsCleared = true;
	for (CellClass * slot : slots) {
		slotsCleared = slotsCleared && slot == nullptr;
	}
	Check("destruct: the old entries cleared", slotsCleared);
	Check("destruct: room for 0x40000", MapClass::Instance.Cells.Capacity == 0x40000
		&& MapClass::Instance.Cells.Items != slots && MapClass::Instance.Cells.IsAllocated);
	bool allNull = MapClass::Instance.Cells.Items != nullptr;
	for (int i = 0; i < MapClass::Instance.Cells.Capacity && allNull; ++i) {
		allNull = MapClass::Instance.Cells.Items[i] == nullptr;
	}
	Check("destruct: every new entry cleared", allNull);

	// Room for 0x40000 already: the vector stays; only the cells go. A
	// cell the map does not list keeps its pointers.
	Watched * const listedFirst = new Watched(10);
	Watched * const listedLast = new Watched(11);
	Watched kept(12);
	for (Watched * cell : {listedFirst, listedLast, &kept}) {
		cell->BridgeOwnerCell = &kept;
		cell->unknown_30 = marker;
	}
	CellClass ** const grown = MapClass::Instance.Cells.Items;
	grown[5] = listedFirst;
	grown[0x3FFFF] = listedLast;
	deletions.clear();
	MapClass::Instance.DestructCells();
	Check("destruct: full size, the two cells", deletions.size() == 2 && deletions[0].Id == 10
		&& deletions[1].Id == 11 && deletions[0].AllCleared == false);
	Check("destruct: full size, only the listed cells cleared first", kept.BridgeOwnerCell == &kept
		&& kept.unknown_30 == marker && live.size() == 1 && live[0] == &kept);
	Check("destruct: full size, the same vector", MapClass::Instance.Cells.Items == grown
		&& MapClass::Instance.Cells.Capacity == 0x40000 && grown[5] == nullptr && grown[0x3FFFF] == nullptr);

	// No cells at all: nothing deleted.
	deletions.clear();
	MapClass::Instance.DestructCells();
	Check("destruct: nothing to delete", deletions.empty());
	MapClass::Instance.Cells.Clear();
	kept.BridgeOwnerCell = nullptr;
	kept.unknown_30 = nullptr;
}

} // namespace

int main()
{
	TestDestruct();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
