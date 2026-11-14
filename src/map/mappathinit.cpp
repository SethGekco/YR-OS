#include "map/mapclass.h"

#include "astar/astarclass.h"

#include <cstring>
#include <new>

// gamemd 0x567110 MapClass::InitPathfinding() (?)
void MapClass::InitPathfinding()
{
	if (LevelAndPassability != nullptr) { // +0x68
		::operator delete(LevelAndPassability); // 0x7C8B3D
		LevelAndPassability = nullptr;
	}
	if (LevelAndPassabilityStruct2pointer_70 != nullptr) { // +0x70
		::operator delete(LevelAndPassabilityStruct2pointer_70);
		LevelAndPassabilityStruct2pointer_70 = nullptr;
	}
	int const side = MapRect.Width + 1 + MapRect.Height; // +0xF4, +0xF8
	int const count = side * side;
	ValidMapCellCount = count; // +0x6C

	auto * const entries = static_cast<CellLevelPassabilityStruct *>(
		::operator new(static_cast<std::size_t>(count) * sizeof(CellLevelPassabilityStruct), std::nothrow)); // 0x7C8E17
	if (entries != nullptr) {
		std::memset(entries, 0, static_cast<std::size_t>(count) * sizeof(CellLevelPassabilityStruct));
		for (int i = 0; i < count; ++i) {
			entries[i].CellPassability = 7; // OutsideMap
			entries[i].CellLevel = 0;
		}
	}
	LevelAndPassability = entries;
	auto * const second = static_cast<LevelAndPassabilityStruct2 *>(
		::operator new(static_cast<std::size_t>(count) * 10, std::nothrow));
	if (second != nullptr) {
		std::memset(second, 0, static_cast<std::size_t>(count) * 10);
	}
	LevelAndPassabilityStruct2pointer_70 = second;

	AStarClass::Instance.SetMapDimensions(MapRect); // 0x87E8B8, 0x42AC00

	// Each level's growth step: the map's area times 4 over 4, 16, 64
	// (idiv: toward zero).
	for (int level = 0; level < 3; ++level) {
		int const scale = 1 << (level + 1);
		SubzoneTracking[level].CapacityIncrement = MapRect.Width * MapRect.Height * 4 / (scale * scale); // +0xA0 + 0x18 * level
	}

	Overpass(false);          // 0x568BB0
	RebuildZoneConnections(); // 0x56D6E0
	Update_Pathfinding_1();   // 0x56C510, its answer unused
	for (int level = 2; level >= 0; --level) {
		SubzoneTracking[level].Clear(); // +0x8C + 0x18 * level, slot 3
		RebuildSubzones(level);         // 0x581F90
	}
	AStarClass::Instance.AllocateLevelTables(); // 0x42C1C0
}

#include "terrain/veinholemonsterclass.h"
#include "types/tiberiumclass.h"

// gamemd 0x581090 MapClass::FreeZoneTables() (?)
void MapClass::FreeZoneTables()
{
	for (unsigned short *& zones : MovementZones) { // +0x18, 13 of them
		if (zones != nullptr) {
			delete[] zones; // 0x7C8B3D
			zones = nullptr;
		}
	}
	if (unknown_pointer_14 != nullptr) { // +0x14
		// The buckets' vector-deleting destructor (slot 0, flag 3), then
		// the table.
		delete[] unknown_pointer_14->Buckets;
		delete unknown_pointer_14;
		unknown_pointer_14 = nullptr;
	}
	for (int level = 0; level < 3; ++level) {
		SubzoneTracking[level].Clear(); // +0x8C + 0x18 * level, slot 3
		HashTable<unsigned, SubzoneConnectionStruct> *& table = unknown_80[level]; // +0x80
		if (table != nullptr) {
			delete[] table->Buckets;
			delete table;
			table = nullptr;
		}
	}
	VeinholeMonsterClass::DeleteAll();                // 0x74D760
	VeinholeMonsterClass::DeleteVeinholeGrowthData(); // 0x74E880
	TiberiumClass::FreeAllSpreadLogic();              // 0x722390
	TiberiumClass::FreeAllGrowthLogic();              // 0x722E50 (a tail jump)
}

// No marker: the code at 0x56CB80 is a label inside the executable's
// function list, reached only through the tables' pointer.
unsigned MapClass::ZoneConnectionHash(unsigned const & key)
{
	return ((key >> 12) & 0xF) | (key & 0xF);
}

namespace {

// A connection table as One_Time makes it: 0x100 buckets (new[], each
// default-constructed with growth 10, then set to 20), the hash function
// and the table's growth step 20. Null when the table cannot be had.
template<class V>
HashTable<unsigned, V> * MakeConnectionTable()
{
	auto * const table = new (std::nothrow) HashTable<unsigned, V>; // 0x7C8E17, 0x10 bytes
	if (table == nullptr) {
		return nullptr;
	}
	table->BucketHashFunction = &MapClass::ZoneConnectionHash; // 0x56CB80
	table->BucketCount = 0x100;
	table->BucketGrowthStep = 0x14;
	table->Buckets = new (std::nothrow) DynamicVectorClass<HashObject<unsigned, V>>[0x100]; // 0x1804 bytes
	if (table->Buckets != nullptr) {
		for (int i = 0; i < table->BucketCount; ++i) {
			table->Buckets[i].CapacityIncrement = 0x14; // +0x14
		}
	}
	return table;
}

} // namespace

// gamemd 0x565800 MapClass::One_Time()
void MapClass::One_Time()
{
	GScreenOneTime();     // 0x4F42A0
	MaxWidth = 0x200;     // +0x14C
	MaxHeight = 0x200;    // +0x150
	MaxNumCells = 0x40000; // +0x154
	AllocateCells();      // slot 22
	if (unknown_pointer_14 == nullptr) { // +0x14
		unknown_pointer_14 = MakeConnectionTable<unsigned>();
	}
	for (int level = 0; level < 3; ++level) {
		SubzoneTracking[level].Clear(); // +0x8C + 0x18 * level, slot 3
		unknown_80[level] = MakeConnectionTable<SubzoneConnectionStruct>(); // +0x80
	}
	for (unsigned short *& zones : MovementZones) { // +0x18, rep stosd 13
		zones = nullptr;
	}
}
