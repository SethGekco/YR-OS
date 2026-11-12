// The map lets go of its cells (wave 11b, middle range).
// VERIFIES 0x565B00 (MapClass::DestructCells)
//
// Expected values by hand from the disassembly. CellClass's deleting
// destructor (0x487E80, the lower range's, not converted) is a pending
// seam whose handler records the cells it is given and what their two
// cleared pointers held at that time.
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/pending.h"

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
	CellClass * Cell;
	unsigned Flags;
	bool AllCleared; // every cell's +0x2C and +0x30 were null by then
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
	static CellClass cells[3];
	AbstractClass * const marker = reinterpret_cast<AbstractClass *>(static_cast<std::uintptr_t>(0x3030));
	for (CellClass & cell : cells) {
		cell.BridgeOwnerCell = &cells[0];
		cell.unknown_30 = marker;
	}
	CellClass * slots[8] = {nullptr, &cells[0], nullptr, nullptr, &cells[1], nullptr, nullptr, &cells[2]};
	std::vector<Deletion> deletions;
	Pending::Handler destroy(0x487E80, [&](CellClass * self, unsigned flags) {
		bool cleared = true;
		for (CellClass const & cell : cells) {
			cleared = cleared && cell.BridgeOwnerCell == nullptr && cell.unknown_30 == nullptr;
		}
		deletions.push_back(Deletion{self, flags, cleared});
	});

	// Room for fewer than 0x40000: the cells go, then the vector grows
	// and is cleared.
	MapClass::Instance.Cells.Items = slots;
	MapClass::Instance.Cells.Capacity = 8;
	MapClass::Instance.Cells.IsAllocated = false;
	MapClass::Instance.DestructCells();
	Check("destruct: each cell deleted once, in order, flag 1", deletions.size() == 3 && deletions[0].Cell == &cells[0]
		&& deletions[1].Cell == &cells[1] && deletions[2].Cell == &cells[2] && deletions[0].Flags == 1
		&& deletions[2].Flags == 1);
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

	// Room for 0x40000 already: the vector stays; only the cells go.
	for (CellClass & cell : cells) {
		cell.BridgeOwnerCell = &cells[1];
		cell.unknown_30 = marker;
	}
	CellClass ** const grown = MapClass::Instance.Cells.Items;
	grown[5] = &cells[2];
	grown[0x3FFFF] = &cells[0];
	deletions.clear();
	MapClass::Instance.DestructCells();
	Check("destruct: full size, the two cells", deletions.size() == 2 && deletions[0].Cell == &cells[2]
		&& deletions[1].Cell == &cells[0] && deletions[0].AllCleared == false);
	Check("destruct: full size, only the listed cells cleared first", cells[2].BridgeOwnerCell == nullptr
		&& cells[0].BridgeOwnerCell == nullptr && cells[1].BridgeOwnerCell == &cells[1]
		&& cells[1].unknown_30 == marker);
	Check("destruct: full size, the same vector", MapClass::Instance.Cells.Items == grown
		&& MapClass::Instance.Cells.Capacity == 0x40000 && grown[5] == nullptr && grown[0x3FFFF] == nullptr);

	// No cells at all: nothing deleted.
	deletions.clear();
	MapClass::Instance.DestructCells();
	Check("destruct: nothing to delete", deletions.empty());
	MapClass::Instance.Cells.Clear();
	for (CellClass & cell : cells) {
		cell.BridgeOwnerCell = nullptr;
		cell.unknown_30 = nullptr;
	}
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
