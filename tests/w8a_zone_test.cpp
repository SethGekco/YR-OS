// VERIFIES 0x56D100 (MapClass::AreCellsInSameZone, named by behavior)
// VERIFIES 0x4D3810 (FootClass::IsInSameZoneAsCoords, slot 179)
// VERIFIES 0x459DD0 (TechnoClass::vt_entry_320, slot 200)
// Whether a mover can get from one cell to another: the zone test of the
// map and the foot object's question on top of it. Expected values are
// worked out by hand from the disassembly. The fakes answer slot 179 with
// a recorded value, so the body is called by its qualified name.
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

void TestMapZones()
{
	GlobalMap global;
	// The zone tables live on a map of their own: the zones are asked of
	// `this`, the areas of the global map.
	Tables tables;
	auto zones = std::make_unique<MapClass>();
	tables.Install(*zones);
	// A rectangle on `zones` under which nothing would be usable or legal.
	zones->VisibleRect = RectangleStruct{0, 0, 0, 0};

	Check("zones: no movement zone", zones->AreCellsInSameZone(&A, &C, -1, false, false, false));
	Check("zones: the same zone", zones->AreCellsInSameZone(&A, &B, 7, false, false, false));
	Check("zones: another zone", !zones->AreCellsInSameZone(&A, &C, 7, false, false, false));
	Check("zones: and back", !zones->AreCellsInSameZone(&C, &A, 7, false, false, false));

	// From outside the usable area but on the map: always.
	Check("zones: from the edge", zones->AreCellsInSameZone(&Edge, &C, 7, false, false, false));
	// From off the map: the zones decide (index 14 against 20 and 14).
	Check("zones: from off the map, another zone", !zones->AreCellsInSameZone(&Off, &B, 7, false, false, false));
	Check("zones: from off the map, the same zone", zones->AreCellsInSameZone(&Off, &EdgeLike, 7, false, false, false));

	// To the edge: only with `mayLeave`, and only from inside.
	Check("zones: to the edge", !zones->AreCellsInSameZone(&A, &Edge, 7, false, false, false));
	Check("zones: to the edge, allowed to leave", zones->AreCellsInSameZone(&A, &Edge, 7, false, false, true));
	Check("zones: off the map even then the zones decide", !zones->AreCellsInSameZone(&A, &Off, 7, false, false, true));
	Check("zones: leaving does not help between usable cells", !zones->AreCellsInSameZone(&A, &C, 7, false, false, true));

	// Each bridge flag goes with its cell: a bridge head asked with its
	// flag has no zone (-1) here, as no zone connection covers it.
	global.At(17, 13).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("zones: the destination on its bridge", !zones->AreCellsInSameZone(&A, &B, 7, false, true, false));
	Check("zones: the start's flag does not touch the destination", zones->AreCellsInSameZone(&A, &B, 7, true, false, false));
	global.At(10, 10).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("zones: the start on its bridge", !zones->AreCellsInSameZone(&A, &B, 7, true, false, false));
	Check("zones: both on bridges without a zone", zones->AreCellsInSameZone(&A, &B, 7, true, true, false));
	Check("zones: neither flag", zones->AreCellsInSameZone(&A, &B, 7, false, false, false));
	// The map's destructor (0x5652C0) frees LevelAndPassability: the
	// tables' own entries are taken back first.
	zones->LevelAndPassability = nullptr;
}

// A foot object heading where the test says, on a bridge or not.
struct Walker : FakeFoot
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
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
	mutable TechnoClass * LastDocker = reinterpret_cast<TechnoClass *>(1);
	mutable TechnoClass * LastBridgeDocker = reinterpret_cast<TechnoClass *>(1);
};

CoordStruct In(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 77, cell.Y * 256 + 200, 55};
}

void TestFootZone()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	TechnoArrayGuard guard;
	GlobalMap global;
	Tables tables;
	tables.Install(MapClass::Instance);

	static FakeTechno plain;
	Check("slot 200: no for a techno", !plain.TechnoClass::vt_entry_320());

	static UnitTypeClass type;
	static Walker walker;
	walker.TypePtr = &type;
	type.MovementZone = 7;
	walker.Heading = In(A);

	Check("foot: the same zone", walker.FootClass::IsInSameZoneAsCoords(In(B)));
	Check("foot: its own destination is asked, with no docker", walker.LastDocker == nullptr);
	Check("foot: its bridge state is asked, with no docker", walker.LastBridgeDocker == nullptr);
	Check("foot: another zone", !walker.FootClass::IsInSameZoneAsCoords(In(C)));
	Check("foot: the recorder was not asked", walker.SameZoneAsked == 0);
	type.MovementZone = -1;
	Check("foot: a type without a movement zone", walker.FootClass::IsInSameZoneAsCoords(In(C)));
	type.MovementZone = 7;
	// The "no cell" cell, (0, 0): never.
	type.MovementZone = 5;
	Check("foot: the no-cell cell", !walker.FootClass::IsInSameZoneAsCoords(CoordStruct{100, 200, 0}));
	type.MovementZone = 7;

	// Slot 200 lets it leave the usable area.
	Check("foot: to the edge", !walker.FootClass::IsInSameZoneAsCoords(In(Edge)));
	walker.MayLeave = true;
	Check("foot: to the edge, allowed to leave", walker.FootClass::IsInSameZoneAsCoords(In(Edge)));
	walker.MayLeave = false;

	// The destination's bridge-head flag and the object's own bridge state.
	global.At(17, 13).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("foot: a bridge head without a zone", !walker.FootClass::IsInSameZoneAsCoords(In(B)));
	global.At(10, 10).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("foot: its own cell's flag alone does not count", !walker.FootClass::IsInSameZoneAsCoords(In(B)));
	walker.OnABridge = true;
	Check("foot: on a bridge itself", walker.FootClass::IsInSameZoneAsCoords(In(B)));
	global.At(17, 13).Flags = 0;
	Check("foot: on a bridge, the destination on the ground", !walker.FootClass::IsInSameZoneAsCoords(In(B)));
	walker.OnABridge = false;
	Check("foot: both on the ground", walker.FootClass::IsInSameZoneAsCoords(In(B)));
}

} // namespace

int main()
{
	TestMapZones();
	TestFootZone();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
