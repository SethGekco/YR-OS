// VERIFIES 0x707F60 (TechnoClass::IsInSameZoneAsCoords, slot 179)
// VERIFIES 0x459D90 (TechnoClass::IsInSameZoneAs, slot 177)
// A techno's zone question (wave 13a): the cell it is heading for (slot 19)
// against the cell of the coordinates, under the type's MovementZone, its
// bridge state (slot 47), the destination's bridge-head flag and slot 200.
// Unlike FootClass's body (tested in w8a_zone_test), the zero coordinates
// always answer yes and the "no cell" cell (0, 0) is asked like any other.
// Expected values by hand from the disassembly, on the zone tables of
// w8a_zone_test (copied below). The fakes answer slot 179 with a recorded
// value, so the body is called by its qualified name.
#include "fakes.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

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

// The zone tables of the mapzone test: 2000 cell entries whose zone index
// is the entry number modulo 50, and for movement zone m the zone number
// m * 100 + index. With MapRect {0, 0, 10, 20} a cell's entry is
// 31 * y + x.
struct Tables
{
	Tables() : Entries(2000), Zones(13, std::vector<unsigned short>(50))
	{
		for (int i = 0; i < 2000; ++i) {
			Entries[static_cast<std::size_t>(i)].ZoneArrayIndex = static_cast<unsigned short>(i % 50);
		}
		for (int zone = 0; zone < 13; ++zone) {
			for (int i = 0; i < 50; ++i) {
				Zones[static_cast<std::size_t>(zone)][static_cast<std::size_t>(i)] = static_cast<unsigned short>(zone * 100 + i);
			}
		}
	}
	void Install(MapClass & map)
	{
		map.MapRect = RectangleStruct{0, 0, 10, 20};
		map.LevelAndPassability = Entries.data();
		map.ValidMapCellCount = 2000;
		for (int zone = 0; zone < 13; ++zone) {
			map.MovementZones[zone] = Zones[static_cast<std::size_t>(zone)].data();
		}
	}
	std::vector<CellLevelPassabilityStruct> Entries;
	std::vector<std::vector<unsigned short>> Zones;
};

// The global map: the area tests are its. Legal cells: 10 < x + y <= 50,
// |x - y| < 10. Usable (VisibleRect {1, 2, 8, 14}, flat ground): 14 <
// x + y <= 44, -8 < x - y < 8.
struct GlobalMap
{
	GlobalMap() : Cells(0x40000, nullptr), Storage(16)
	{
		MapClass & map = MapClass::Instance;
		SavedRect = map.MapRect;
		SavedVisible = map.VisibleRect;
		SavedEntries = map.LevelAndPassability;
		SavedCount = map.ValidMapCellCount;
		for (int zone = 0; zone < 13; ++zone) {
			SavedZones[zone] = map.MovementZones[zone];
		}
		map.Cells.Items = Cells.data();
		map.Cells.Capacity = static_cast<int>(Cells.size());
		map.MapRect = RectangleStruct{0, 0, 10, 20};
		map.VisibleRect = RectangleStruct{1, 2, 8, 14};
		MapClass::InvalidCell = CellClass{};
	}
	~GlobalMap()
	{
		MapClass & map = MapClass::Instance;
		map.Cells.Items = nullptr;
		map.Cells.Capacity = 0;
		map.MapRect = SavedRect;
		map.VisibleRect = SavedVisible;
		map.LevelAndPassability = SavedEntries;
		map.ValidMapCellCount = SavedCount;
		for (int zone = 0; zone < 13; ++zone) {
			map.MovementZones[zone] = SavedZones[zone];
		}
		MapClass::InvalidCell = CellClass{};
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedVisible;
	CellLevelPassabilityStruct * SavedEntries;
	int SavedCount;
	unsigned short * SavedZones[13];
};

// Cells: A (10, 10) is entry 320, zone index 20; B (17, 13) is entry 420,
// index 20 as well; C (11, 10) is entry 321, index 21. All three usable.
// Edge (6, 6) is on the map but outside the usable area (x + y = 12),
// entry 192, index 42; EdgeLike (4, 10), entry 314, index 14, likewise
// (x + y = 14). Off (2, 2) is off the map (x + y = 4), entry 64, index 14.
CellStruct const A{10, 10};
CellStruct const B{17, 13};
CellStruct const C{11, 10};
CellStruct const Edge{6, 6};
CellStruct const EdgeLike{4, 10};
CellStruct const Off{2, 2};

// A techno heading where the test says, on a bridge or not.
struct Spot : FakeTechno
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		++DestinationsAsked;
		LastDocker = docker;
		*result = Heading;
		return result;
	}
	bool IsOnBridge(TechnoClass * docker) const override
	{
		LastBridgeDocker = docker;
		return OnABridge;
	}
	CoordStruct Heading{0, 0, 0};
	bool OnABridge = false;
	mutable int DestinationsAsked = 0;
	mutable TechnoClass * LastDocker = reinterpret_cast<TechnoClass *>(1);
	mutable TechnoClass * LastBridgeDocker = reinterpret_cast<TechnoClass *>(1);
};

CoordStruct In(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 77, cell.Y * 256 + 200, 55};
}

void TestTechnoZone()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	TechnoArrayGuard guard;
	GlobalMap global;
	Tables tables;
	tables.Install(MapClass::Instance);

	static UnitTypeClass type;
	static Spot spot;
	spot.TypePtr = &type;
	type.MovementZone = 7;
	spot.Heading = In(A);

	// Slot 177: a techno can always reach a target.
	Check("177: always", spot.TechnoClass::IsInSameZoneAs(&spot));

	Check("179: the same zone", spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
	Check("179: its own destination is asked, with no docker", spot.LastDocker == nullptr && spot.DestinationsAsked == 1);
	Check("179: its bridge state is asked, with no docker", spot.LastBridgeDocker == nullptr);
	Check("179: another zone", !spot.TechnoClass::IsInSameZoneAsCoords(In(C)));
	Check("179: the recorder was not asked", spot.SameZoneAsked == 0);
	type.MovementZone = -1;
	Check("179: a type without a movement zone", spot.TechnoClass::IsInSameZoneAsCoords(In(C)));
	type.MovementZone = 7;

	// The zero coordinates: yes, before anything else is asked.
	int const asked = spot.DestinationsAsked;
	Check("179: the zero coordinates", spot.TechnoClass::IsInSameZoneAsCoords(CoordStruct{0, 0, 0}));
	Check("179: the zero coordinates ask nothing", spot.DestinationsAsked == asked);
	// Any other point of cell (0, 0) is asked of the zones: entry 0, zone
	// index 0 against A's 20 (FootClass's body says no without asking).
	Check("179: cell (0, 0) goes to the zones", !spot.TechnoClass::IsInSameZoneAsCoords(CoordStruct{100, 200, 0})
		&& spot.DestinationsAsked == asked + 1);
	// From cell (19, 1) (entry 50, index 0, off the map) the zones of
	// cell (0, 0) match: yes.
	spot.Heading = In(CellStruct{19, 1});
	Check("179: cell (0, 0) in the same zone", spot.TechnoClass::IsInSameZoneAsCoords(CoordStruct{100, 200, 0}));
	spot.Heading = In(A);

	// Slot 200 lets it leave the usable area.
	Check("179: to the edge", !spot.TechnoClass::IsInSameZoneAsCoords(In(Edge)));
	spot.MayLeave = true;
	Check("179: to the edge, allowed to leave", spot.TechnoClass::IsInSameZoneAsCoords(In(Edge)));
	spot.MayLeave = false;

	// The destination's bridge-head flag and the object's own bridge state.
	global.At(17, 13).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("179: a bridge head without a zone", !spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
	global.At(10, 10).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("179: its own cell's flag alone does not count", !spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
	spot.OnABridge = true;
	Check("179: on a bridge itself", spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
	global.At(17, 13).Flags = 0;
	Check("179: on a bridge, the destination on the ground", !spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
	spot.OnABridge = false;
	Check("179: both on the ground", spot.TechnoClass::IsInSameZoneAsCoords(In(B)));
}

} // namespace

int main()
{
	TestTechnoZone();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
