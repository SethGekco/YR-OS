// IsometricTileTypeClass's loading constructor (noinit_t), run in place on
// a tile type the C++ default constructor made (ConstructNoInit). Expected
// values by hand from the disassembly of 0x544A00: ObjectTypeClass's
// loading constructor (0x5F7320: the image pointer cleared, the charger
// voxels cleared), then CellColors (+0x2A4) as an empty list: Items 0,
// Capacity 0, IsInitialized 1, IsAllocated 0, Count 0, CapacityIncrement
// 10 (what it held is dropped, not freed); nothing else of the tile type's
// own fields is written (then the four vtables).
#include "isotiletype/isometrictiletypeclass.h"

#include <cstdint>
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

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// VERIFIES 0x544A00
void TestConstructNoInit()
{
	IsometricTileTypeClass * const tile = new IsometricTileTypeClass; // never freed, as the game's types
	// Scribbles over every word the constructor writes and some it leaves.
	unsigned short * held[2] = {Fake<unsigned short>(0x5100), Fake<unsigned short>(0x5200)};
	tile->CellColors.Items = held;
	tile->CellColors.Capacity = 2;
	tile->CellColors.IsInitialized = false;
	tile->CellColors.IsAllocated = true;
	tile->CellColors.Count = 2;
	tile->CellColors.CapacityIncrement = 3;
	tile->Image = Fake<SHPStruct>(0x6100);
	tile->ChargerTurrets[4].VXL = Fake<VoxLib>(0x6200);
	tile->NextVariant = Fake<IsometricTileTypeClass>(0x6300);
	tile->ArrayIndex = 41;
	tile->MarbleMadnessTile = 77;

	tile->ConstructNoInit();

	Check("CellColors: no storage", tile->CellColors.Items == nullptr && tile->CellColors.Capacity == 0);
	Check("CellColors: initialized, owns nothing", tile->CellColors.IsInitialized && !tile->CellColors.IsAllocated);
	Check("CellColors: count 0, growth 10", tile->CellColors.Count == 0 && tile->CellColors.CapacityIncrement == 10);
	Check("CellColors: the old block dropped, not touched", held[0] == Fake<unsigned short>(0x5100)
		&& held[1] == Fake<unsigned short>(0x5200));
	Check("ObjectTypeClass's part ran: image and charger voxel cleared", tile->Image == nullptr
		&& tile->ChargerTurrets[4].VXL == nullptr);
	Check("the tile type's other fields kept", tile->NextVariant == Fake<IsometricTileTypeClass>(0x6300)
		&& tile->ArrayIndex == 41 && tile->MarbleMadnessTile == 77);
	tile->NextVariant = nullptr;
	tile->Image = nullptr;
}

} // namespace

int main()
{
	TestConstructNoInit();
	if (failures == 0) {
		std::printf("w27b15 iso tile noinit: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
