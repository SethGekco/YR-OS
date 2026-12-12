#pragma once

// The small world the wave 10a tests share (not a game function): a map of
// 16 x 16 cells with the path finder's arrays and tables, a rules object, a
// scenario, a tactical view and the pending-seam helpers. Each test
// executable builds one World and keeps it for its whole run.

#include "w29_padaircraft.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace W10a {

inline int failures = 0;

inline void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

inline void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// A tile file of up to four cells as IsometricTileTypeClass::LoadTileFile
// leaves it: the header, one pointer per cell, and the cells' headers.
struct TileFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[4];
	IsoTileCellImage Images[4];

	// `count` cells across, one down, every cell present, 60 x 30.
	explicit TileFile(int count = 1)
	{
		Header.CellsAcross = count;
		Header.CellsDown = 1;
		Header.CellWidth = 60;
		Header.CellHeight = 30;
		for (int i = 0; i < 4; ++i) {
			Images[i] = IsoTileCellImage{};
			Cells[i] = i < count ? &Images[i] : nullptr;
		}
	}
	SHPStruct * AsImage() { return reinterpret_cast<SHPStruct *>(&Header); }
};

struct World
{
	static constexpr int Side = 16;

	World() : Pointers(0x40000, nullptr), Storage(Side * Side)
	{
		MapClass & map = MapClass::Instance;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(y * Side + x)];
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 0xFFFF;
				Pointers[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
		map.Cells.Items = Pointers.data();
		map.Cells.Capacity = static_cast<int>(Pointers.size());
		// 16 entries a row (Width + 1 + Height). The legal cells
		// (MapClass::CoordinatesLegal, the surface indices) are those with
		// 4 < x + y <= 26 and x and y less than 4 apart: the tests work
		// around (5, 5). Every cell with x + y above its level is inside
		// the usable area.
		map.MapRect = RectangleStruct{0, 0, 4, 11};
		map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
		// The bounds' right and bottom words, which the aircraft tracker
		// (0x412AC0, reached from every explosion through DamageArea)
		// divides by a twentieth of unchecked: 20, one cell a column and a
		// row (the executable faults on a map whose bounds are under 20,
		// FIX AircraftTrackerSmallMap).
		map.MapCoordBounds.Right = 20;
		map.MapCoordBounds.Bottom = 20;
		for (int i = 0; i < Side * Side; ++i) {
			Entries[i] = CellLevelPassabilityStruct{};
			Sub[i] = LevelAndPassabilityStruct2{};
		}
		map.LevelAndPassability = Entries;
		map.ValidMapCellCount = Side * Side;
		map.LevelAndPassabilityStruct2pointer_70 = Sub;
		map.unknown_pointer_14 = new HashTable<unsigned, unsigned>;
		map.unknown_pointer_14->Buckets = new DynamicVectorClass<HashObject<unsigned, unsigned>>[256];
		map.unknown_pointer_14->BucketCount = 256;
		for (int level = 0; level < 3; ++level) {
			map.unknown_80[level] = new HashTable<unsigned, SubzoneConnectionStruct>;
			map.unknown_80[level]->Buckets = new DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>[256];
			map.unknown_80[level]->BucketCount = 256;
			map.SubzoneTracking[level].Clear();
		}
		for (unsigned short *& zones : map.MovementZones) {
			zones = nullptr;
		}
		map.ZoneConnections.Clear();
		map.unknown_74 = map.unknown_78 = map.unknown_7C = 0;

		RulesClass::Instance = &Rules;
		W29PadAircraft::Fill(Rules); // the pad aircraft the building costs read
		// The per-difficulty lists the base planner (0x5054B0) reads at
		// the house's difficulty: three zeros, no extra refinery or
		// defence gap; the rules' destructor frees them.
		for (int difficulty = 0; difficulty < 3; ++difficulty) {
			Rules.AlliedBaseDefenseCounts.AddItem(0); // +0xD80
			Rules.SovietBaseDefenseCounts.AddItem(0); // +0xD9C
			Rules.ThirdBaseDefenseCounts.AddItem(0);  // +0xDB8
			Rules.AISlaveMinerNumber.AddItem(1);      // +0x133C (one miner: no extra refinery)
			Rules.AIExtraRefineries.AddItem(0);       // +0x1374
		}
		ScenarioClass::Instance = &Scenario;
		Scenario.Random = Randomizer(1234u);
		Tactical.TacticalPos = Point2D{0, 0};
		Tactical.view_bound = RectangleStruct{0, 0, 640, 400};
		TacticalClass::Instance = &Tactical;
		DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
		HouseClass::CurrentPlayer = nullptr;
		Game::IsActive = false;
		Unsorted::ScenarioInit = 0;
		Unsorted::ArmageddonMode = false;
		Unsorted::CurrentFrame = 100;
		// Clear ground, road and rough ground can be walked on.
		GroundType::Array[static_cast<int>(LandType::Clear)].Cost[2] = 1.0f;
		GroundType::Array[static_cast<int>(LandType::Road)].Cost[2] = 1.0f;
		GroundType::Array[static_cast<int>(LandType::Rough)].Cost[2] = 1.0f;
		GroundType::Array[static_cast<int>(LandType::Tiberium)].Cost[2] = 1.0f;
		GroundType::Array[static_cast<int>(LandType::Tunnel)].Cost[2] = 1.0f;
		Reset();
		static bool const registered = std::atexit(&World::Release_At_Exit) == 0;
		static_cast<void>(registered);
		Last = this;
	}

	// The map's destructor (MapClass::~MapClass, run on the one map at
	// exit) frees the path finder's arrays: this world's own are taken
	// back first (the tables are the heap's, and it frees them), when the
	// world goes or, for a world never deleted, at exit (the handler is
	// registered after the map was made, so it runs before the map's
	// destructor).
	~World()
	{
		Release(this);
		if (Last == this) {
			Last = nullptr;
		}
	}
	static void Release(World * world)
	{
		if (world == nullptr) {
			return;
		}
		MapClass & map = MapClass::Instance;
		if (map.LevelAndPassability == world->Entries) {
			map.LevelAndPassability = nullptr;
		}
		if (map.LevelAndPassabilityStruct2pointer_70 == world->Sub) {
			map.LevelAndPassabilityStruct2pointer_70 = nullptr;
		}
	}
	static void Release_At_Exit() { Release(Last); }
	static inline World * Last = nullptr;

	CellClass & At(int x, int y) { return Storage[static_cast<std::size_t>(y * Side + x)]; }
	CellLevelPassabilityStruct & Entry(int x, int y) { return Entries[y * Side + x]; }
	LevelAndPassabilityStruct2 & SubEntry(int x, int y) { return Sub[y * Side + x]; }

	// Every cell back to bare clear ground.
	void Reset()
	{
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = At(x, y);
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.OverlayTypeIndex = -1;
				cell.OverlayData = 0;
				cell.Land = LandType::Clear;
				cell.SlopeIndex = 0;
				cell.Level = 0;
				cell.SubTileIndex = 0;
				cell.Passability = 0;
				cell.Flags = 0;
				cell.TubeIndex = -1;
				cell.WallOwnerIndex = -1;
				cell.BlockedNeighbours = 0;
				cell.unknown_11D = 0;
				cell.FirstObject = nullptr;
				cell.AltObject = nullptr;
				Entry(x, y) = CellLevelPassabilityStruct{};
				SubEntry(x, y) = LevelAndPassabilityStruct2{};
				// The rim is outside the map as far as the zone code goes
				// (PassabilityType 7), so its floods stop there.
				if (x == 0 || y == 0 || x == Side - 1 || y == Side - 1) {
					Entry(x, y).CellPassability = 7;
				}
			}
		}
		// The zones and the three levels of subzones numbered afresh for
		// that ground: one zone inside the rim.
		MapClass & map = MapClass::Instance;
		map.Update_Pathfinding_1();
		for (int level = 0; level < 3; ++level) {
			map.RebuildSubzones(level);
		}
	}

	// The redraw rectangles and radar cells queued so far; Forget empties
	// both lists.
	static int DirtyCount() { return Drawing::DirtyAreas.Count; }
	static RectangleStruct const & Dirty(int index) { return Drawing::DirtyAreas.Items[index].Rect; }
	static int RadarCount() { return RadarClass::Instance.unknown_cells_1224.Count; }
	static bool RadarHas(int x, int y)
	{
		DynamicVectorClass<CellStruct> const & queued = RadarClass::Instance.unknown_cells_1224;
		for (int i = 0; i < queued.Count; ++i) {
			if (queued.Items[i].X == x && queued.Items[i].Y == y) {
				return true;
			}
		}
		return false;
	}
	static void Forget()
	{
		Drawing::DirtyAreas.Count = 0;
		RadarClass::Instance.unknown_cells_1224.Count = 0;
	}

	std::vector<CellClass *> Pointers;
	std::vector<CellClass> Storage;
	CellLevelPassabilityStruct Entries[Side * Side];
	LevelAndPassabilityStruct2 Sub[Side * Side];
	RulesClass Rules;
	ScenarioClass Scenario;
	TacticalClass Tactical{};
};

// Replaces a type array's storage for the length of a scope.
template<class T>
struct LentArray
{
	LentArray(DynamicVectorClass<T> & vector, T * items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items;
		vector.Count = count;
		vector.Capacity = count;
		vector.IsAllocated = false;
	}
	~LentArray()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

} // namespace W10a
