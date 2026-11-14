// VERIFIES 0x7107E0 (IndexClass<VoxelCacheStruct *>::Search_For_Node)
// The voxel caches' copy of the index search (wave 15a), reached through
// operator[] and Is_Present as TechnoClass::DrawVoxel does: the table
// sorted on the first search after a change (the archive forgotten), then
// a binary search on the signed ids. Expected values by hand.
#include "runtime/indexclass.h"

#include <cstdint>
#include <cstdio>

struct VoxelCacheStruct;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

VoxelCacheStruct * Cache(std::uintptr_t n)
{
	return reinterpret_cast<VoxelCacheStruct *>(n * 0x10);
}

} // namespace

int main()
{
	IndexClass<VoxelCacheStruct *> index;
	Check("empty: nothing", index[4] == nullptr);
	index.Add_Index(40, Cache(4));
	index.Add_Index(-7, Cache(7));
	index.Add_Index(12, Cache(12));
	index.Add_Index(3, Cache(3));
	index.Archive = &index.IndexTable[0]; // id 40
	Check("unsorted", !index.IsSorted);
	Check("found", index[12] == Cache(12) && index.IsSorted);
	Check("signed order", index.IndexTable[0].ID == -7 && index.IndexTable[1].ID == 3 && index.IndexTable[2].ID == 12
		&& index.IndexTable[3].ID == 40);
	Check("the found pair archived", index.Archive == &index.IndexTable[2]);
	Check("the lowest, the highest", index[-7] == Cache(7) && index.Archive == &index.IndexTable[0]
		&& index[40] == Cache(4) && index.Archive == &index.IndexTable[3]);
	Check("missing ids", index[5] == nullptr && !index.Is_Present(-100) && !index.Is_Present(41)
		&& index.Archive == &index.IndexTable[3]);
	// A change unsorts the table; the next search sorts it and forgets the
	// archive before it searches.
	index.Add_Index(-20, Cache(20));
	Check("added: unsorted", !index.IsSorted);
	Check("a missing id after the change", !index.Is_Present(6) && index.IsSorted && index.Archive == nullptr
		&& index.IndexTable[0].ID == -20);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
