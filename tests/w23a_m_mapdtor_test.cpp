// VERIFIES 0x5652C0
// VERIFIES 0x40B070
// VERIFIES 0x4AEBF0
//
// MapClass::~MapClass (0x5652C0): every veinhole monster and the shared
// vein map go, both cell processes of every ore type are freed, the path
// finder's two arrays and the four connection tables are freed and
// nulled; the subzone records (0x40B070 each) and the other members go
// with the map. DisplayClass's deleting destructor (0x4AEBF0) runs it.
// The blocks freed are seen through this executable's own operator
// delete. Expected values by hand from the pseudocode.
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "map/mapclass.h"
#include "terrain/veinholemonsterclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

// --- Every block freed while Recording ----------------------------------------

namespace {

bool Recording = false;
void * Freed[64];
int FreedCount = 0;

void Note(void * pointer)
{
	if (Recording && pointer != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = pointer;
	}
}

bool Was_Freed(void const * pointer)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == pointer) {
			return true;
		}
	}
	return false;
}

// A block of objects with destructors comes back to delete[] at its array
// cookie, one size_t before the first object.
bool Was_Freed_Array(void const * first)
{
	return Was_Freed(first) || Was_Freed(static_cast<char const *>(first) - sizeof(std::size_t));
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}
void * operator new[](std::size_t size) { return ::operator new(size); }
void * operator new(std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void * operator new[](std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void operator delete(void * pointer) noexcept
{
	Note(pointer);
	std::free(pointer);
}
void operator delete[](void * pointer) noexcept { ::operator delete(pointer); }
void operator delete(void * pointer, std::size_t) noexcept { ::operator delete(pointer); }
void operator delete[](void * pointer, std::size_t) noexcept { ::operator delete(pointer); }

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// What a map holds for the destructor to free, and the global state it
// clears; the pointers kept to see them freed.
struct Planted
{
	void * Entries = nullptr;
	void * Second = nullptr;
	HashTable<unsigned, unsigned> * Zones = nullptr;
	void * ZoneBuckets = nullptr;
	HashTable<unsigned, SubzoneConnectionStruct> * Level = nullptr;
	void * LevelBuckets = nullptr;
	void * VeinMap = nullptr;
	void * Monsters = nullptr;
	void * SpreadNodes = nullptr;
	void * GrowthCells = nullptr;
	char * Tracking = nullptr;
};

Planted Plant(MapClass & map, TiberiumClass & ore)
{
	Planted planted;
	map.LevelAndPassability = static_cast<CellLevelPassabilityStruct *>(::operator new(16 * 4));
	planted.Entries = map.LevelAndPassability;
	map.LevelAndPassabilityStruct2pointer_70 = static_cast<LevelAndPassabilityStruct2 *>(::operator new(16 * 10));
	planted.Second = map.LevelAndPassabilityStruct2pointer_70;
	map.unknown_pointer_14 = new HashTable<unsigned, unsigned>;
	map.unknown_pointer_14->Buckets = new DynamicVectorClass<HashObject<unsigned, unsigned>>[4];
	map.unknown_pointer_14->BucketCount = 4;
	planted.Zones = map.unknown_pointer_14;
	planted.ZoneBuckets = map.unknown_pointer_14->Buckets;
	// Only level 1 has a table: levels 0 and 2 are skipped.
	map.unknown_80[0] = nullptr;
	map.unknown_80[1] = new HashTable<unsigned, SubzoneConnectionStruct>;
	map.unknown_80[1]->Buckets = new DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>[4];
	map.unknown_80[1]->BucketCount = 4;
	map.unknown_80[2] = nullptr;
	planted.Level = map.unknown_80[1];
	planted.LevelBuckets = map.unknown_80[1]->Buckets;
	// Two subzone records (each through 0x40B070 when the block goes).
	map.SubzoneTracking[1].AddItem(SubzoneTrackingStruct{});
	map.SubzoneTracking[1].AddItem(SubzoneTrackingStruct{});
	planted.Tracking = reinterpret_cast<char *>(map.SubzoneTracking[1].Items);

	// Two empty monster slots: nothing to delete, the list emptied.
	VeinholeMonsterClass::Array.AddItem(nullptr);
	VeinholeMonsterClass::Array.AddItem(nullptr);
	planted.Monsters = VeinholeMonsterClass::Array.Items;
	VeinholeMonsterClass::SharedVeinMap = static_cast<unsigned char *>(::operator new(32));
	planted.VeinMap = VeinholeMonsterClass::SharedVeinMap;

	ore.SpreadLogic.Nodes = static_cast<PriorityQueueNode *>(::operator new(16));
	ore.SpreadLogic.Count = 5;
	planted.SpreadNodes = ore.SpreadLogic.Nodes;
	ore.GrowthLogic.CellIndexesWithTiberium = static_cast<bool *>(::operator new(16));
	ore.GrowthLogic.Count = 6;
	planted.GrowthCells = ore.GrowthLogic.CellIndexesWithTiberium;
	return planted;
}

void Expect_Freed(Planted const & planted, TiberiumClass const & ore, char const * who)
{
	char label[128];
	auto check = [&](char const * what, bool ok) {
		std::snprintf(label, sizeof(label), "%s: %s", who, what);
		Check(label, ok);
	};
	check("the passability arrays freed", Was_Freed(planted.Entries) && Was_Freed(planted.Second));
	check("the zone table and its buckets freed", Was_Freed(planted.Zones) && Was_Freed_Array(planted.ZoneBuckets));
	check("the level table and its buckets freed", Was_Freed(planted.Level) && Was_Freed_Array(planted.LevelBuckets));
	// delete[] of the records' block (0x40B070 on each): the block starts
	// at the array cookie before the first record.
	check("the subzone records freed", Was_Freed_Array(planted.Tracking));
	check("the monster list emptied", VeinholeMonsterClass::Array.Count == 0 && VeinholeMonsterClass::Array.Capacity == 0
		&& VeinholeMonsterClass::Array.Items == nullptr && !VeinholeMonsterClass::Array.IsAllocated
		&& Was_Freed(planted.Monsters));
	check("the shared vein map freed", VeinholeMonsterClass::SharedVeinMap == nullptr && Was_Freed(planted.VeinMap));
	check("spreading freed", ore.SpreadLogic.Nodes == nullptr && ore.SpreadLogic.Count == 0 && Was_Freed(planted.SpreadNodes));
	check("growth freed", ore.GrowthLogic.CellIndexesWithTiberium == nullptr && ore.GrowthLogic.Count == 0
		&& Was_Freed(planted.GrowthCells));
}

} // namespace

int main()
{
	TiberiumClass * const ore = new TiberiumClass("W23AMTIB");

	// A map of the test's own: its arrays freed and the global lists
	// cleared; the one map's tagged cells are left alone (they are the one
	// map's member in the executable).
	CellClass::TaggedCells.AddItem(CellStruct{3, 4});
	{
		MapClass * const map = new MapClass;
		Planted const planted = Plant(*map, *ore);
		FreedCount = 0;
		Recording = true;
		delete map;
		Recording = false;
		Expect_Freed(planted, *ore, "map");
	}
	Check("map: the one map's tagged cells kept", CellClass::TaggedCells.Count == 1
		&& CellClass::TaggedCells.Items[0].X == 3 && CellClass::TaggedCells.Items[0].Y == 4);

	// The pointers already null: nothing is freed twice (a second map,
	// nothing planted, the lists already empty).
	{
		MapClass * const map = new MapClass;
		FreedCount = 0;
		Recording = true;
		delete map;
		Recording = false;
		Check("bare map: the map itself freed, the lists still empty", Was_Freed(map)
			&& VeinholeMonsterClass::Array.Count == 0 && VeinholeMonsterClass::SharedVeinMap == nullptr
			&& ore->SpreadLogic.Nodes == nullptr);
	}

	// DisplayClass's deleting destructor: the map's destructor runs.
	{
		DisplayClass * const display = new DisplayClass;
		Planted const planted = Plant(*display, *ore);
		FreedCount = 0;
		Recording = true;
		delete display;
		Recording = false;
		Expect_Freed(planted, *ore, "display");
	}

	CellClass::TaggedCells.Clear();
	TiberiumClass::Array.RemoveItem(TiberiumClass::Array.FindItemIndex(ore)); // left undeleted
	if (failures == 0) {
		std::printf("w23a_m_mapdtor: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
