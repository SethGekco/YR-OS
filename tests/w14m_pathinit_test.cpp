// VERIFIES 0x567110 (MapClass::InitPathfinding (?))
// VERIFIES 0x581090 (MapClass::FreeZoneTables (?))
//
// Wave 14b, middle range: the path finder's tables made anew for the map,
// and the zone tables freed at shutdown.
// Expected values by hand from the disassembly: the table size, the growth
// steps, the path finder's dimension. The calls it makes (Overpass,
// RebuildZoneConnections, Update_Pathfinding_1, RebuildSubzones,
// AStarClass's SetMapDimensions and AllocateLevelTables) are converted and
// verified elsewhere; what they leave is compared with the same calls made
// by hand in the order of the disassembly, and with a second run.
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "terrain/veinholemonsterclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

using namespace W10a;

namespace {

struct Snapshot
{
	std::vector<unsigned char> Entries;
	std::vector<unsigned char> Second;
	int Zones = 0;
	int Subzones[3] = {};
	int Tracked[3] = {};
	int Connections = 0;

	bool operator==(Snapshot const & other) const
	{
		return Entries == other.Entries && Second == other.Second && Zones == other.Zones
			&& std::memcmp(Subzones, other.Subzones, sizeof Subzones) == 0
			&& std::memcmp(Tracked, other.Tracked, sizeof Tracked) == 0 && Connections == other.Connections;
	}
};

Snapshot Take()
{
	MapClass & map = MapClass::Instance;
	Snapshot shot;
	int const count = map.ValidMapCellCount;
	unsigned char const * entries = reinterpret_cast<unsigned char const *>(map.LevelAndPassability);
	unsigned char const * second = reinterpret_cast<unsigned char const *>(map.LevelAndPassabilityStruct2pointer_70);
	shot.Entries.assign(entries, entries + count * 4);
	shot.Second.assign(second, second + count * 10);
	shot.Zones = map.somecount_4C;
	shot.Subzones[0] = map.unknown_74;
	shot.Subzones[1] = map.unknown_78;
	shot.Subzones[2] = map.unknown_7C;
	for (int level = 0; level < 3; ++level) {
		shot.Tracked[level] = map.SubzoneTracking[level].Count;
	}
	shot.Connections = map.ZoneConnections.Count;
	return shot;
}

void FreeTables()
{
	MapClass & map = MapClass::Instance;
	::operator delete(map.LevelAndPassability);
	::operator delete(map.LevelAndPassabilityStruct2pointer_70);
	map.LevelAndPassability = nullptr;
	map.LevelAndPassabilityStruct2pointer_70 = nullptr;
}

void TestInitPathfinding(World & world)
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	CellLevelPassabilityStruct * const worldEntries = map.LevelAndPassability;
	LevelAndPassabilityStruct2 * const worldSecond = map.LevelAndPassabilityStruct2pointer_70;
	int const worldCount = map.ValidMapCellCount;
	// The world's tables are not the allocator's: not handed over.
	map.LevelAndPassability = nullptr;
	map.LevelAndPassabilityStruct2pointer_70 = nullptr;
	map.ValidMapCellCount = 3;
	for (auto & tracking : map.SubzoneTracking) {
		tracking.CapacityIncrement = 10;
	}

	map.InitPathfinding();
	// MapRect is 4 x 11: (4 + 1 + 11) squared entries.
	Check("init pathfinding: 256 entries", map.ValidMapCellCount == 256 && map.LevelAndPassability != nullptr
		&& map.LevelAndPassabilityStruct2pointer_70 != nullptr);
	// 4 * 11 * 4 = 176 over 4, 16, 64: 44, 11, 2 (toward zero).
	Check("init pathfinding: the growth steps", map.SubzoneTracking[0].CapacityIncrement == 44
		&& map.SubzoneTracking[1].CapacityIncrement == 11 && map.SubzoneTracking[2].CapacityIncrement == 2);
	Check("init pathfinding: the path finder sized", AStarClass::MapCellDimension == 16);
	Check("init pathfinding: zones and subzones numbered", map.somecount_4C > 1 && map.unknown_74 > 1
		&& map.unknown_78 > 1 && map.unknown_7C > 1);
	bool outside = false;
	bool inside = false;
	for (int i = 0; i < map.ValidMapCellCount; ++i) {
		outside = outside || map.LevelAndPassability[i].CellPassability == 7;
		inside = inside || map.LevelAndPassability[i].CellPassability != 7;
	}
	Check("init pathfinding: entries of cells set, the rest outside the map", outside && inside);
	Snapshot const first = Take();

	// Again: the old tables freed, the same result.
	map.InitPathfinding();
	Check("init pathfinding: a second run alike", Take() == first);

	// By hand, in the disassembly's order.
	FreeTables();
	int const count = 256;
	map.ValidMapCellCount = count;
	map.LevelAndPassability = static_cast<CellLevelPassabilityStruct *>(::operator new(count * 4));
	std::memset(map.LevelAndPassability, 0, count * 4);
	for (int i = 0; i < count; ++i) {
		map.LevelAndPassability[i].CellPassability = 7;
	}
	map.LevelAndPassabilityStruct2pointer_70 = static_cast<LevelAndPassabilityStruct2 *>(::operator new(count * 10));
	std::memset(map.LevelAndPassabilityStruct2pointer_70, 0, count * 10);
	AStarClass::Instance.SetMapDimensions(map.MapRect);
	map.Overpass(false);
	map.RebuildZoneConnections();
	map.Update_Pathfinding_1();
	for (int level = 2; level >= 0; --level) {
		map.SubzoneTracking[level].Clear();
		map.RebuildSubzones(level);
	}
	AStarClass::Instance.AllocateLevelTables();
	Check("init pathfinding: the calls by hand alike", Take() == first);

	FreeTables();
	map.LevelAndPassability = worldEntries;
	map.LevelAndPassabilityStruct2pointer_70 = worldSecond;
	map.ValidMapCellCount = worldCount;
	for (auto & tracking : map.SubzoneTracking) {
		tracking.Clear();
		tracking.CapacityIncrement = 10;
	}
	world.Reset();
}

void TestFreeZoneTables(World & world)
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	// The world's tables (made with new, the buckets with new[]), zones
	// and subzones numbered, one bucket filled.
	map.Update_Pathfinding_1();
	for (int level = 2; level >= 0; --level) {
		map.SubzoneTracking[level].Clear();
		map.RebuildSubzones(level);
	}
	Check("free zones: tables there first", map.MovementZones[0] != nullptr && map.MovementZones[12] != nullptr
		&& map.SubzoneTracking[0].Count > 0);
	map.unknown_pointer_14->Buckets[3].AddItem(HashObject<unsigned, unsigned>{1, 1});
	// Two veinhole monster entries, null (passed over), and the list's
	// storage given back.
	VeinholeMonsterClass::Array.AddItem(nullptr);
	VeinholeMonsterClass::Array.AddItem(nullptr);

	map.FreeZoneTables();
	bool zonesFreed = true;
	for (unsigned short * zones : map.MovementZones) {
		zonesFreed = zonesFreed && zones == nullptr;
	}
	Check("free zones: the 13 movement zone tables", zonesFreed);
	Check("free zones: the connection tables", map.unknown_pointer_14 == nullptr && map.unknown_80[0] == nullptr
		&& map.unknown_80[1] == nullptr && map.unknown_80[2] == nullptr);
	Check("free zones: the subzone lists emptied", map.SubzoneTracking[0].Count == 0 && map.SubzoneTracking[1].Count == 0
		&& map.SubzoneTracking[2].Count == 0);
	Check("free zones: the veinhole monsters", VeinholeMonsterClass::Array.Count == 0);
	// Again with nothing left: nothing happens.
	map.FreeZoneTables();
	Check("free zones: twice", map.unknown_pointer_14 == nullptr);

	// The world's tables back, as World makes them.
	map.unknown_pointer_14 = new HashTable<unsigned, unsigned>;
	map.unknown_pointer_14->Buckets = new DynamicVectorClass<HashObject<unsigned, unsigned>>[256];
	map.unknown_pointer_14->BucketCount = 256;
	for (int level = 0; level < 3; ++level) {
		map.unknown_80[level] = new HashTable<unsigned, SubzoneConnectionStruct>;
		map.unknown_80[level]->Buckets = new DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>[256];
		map.unknown_80[level]->BucketCount = 256;
	}
	world.Reset();
}

} // namespace

int main()
{
	static World world;
	TestInitPathfinding(world);
	TestFreeZoneTables(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
