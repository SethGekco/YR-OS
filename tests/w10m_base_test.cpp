// VERIFIES 0x586E50 (MapClass::ClampToUsableArea),
// VERIFIES 0x56DC20 (MapClass::NearByLocation),
// VERIFIES 0x501AC0 (HouseClass::RandomCellInZone),
// VERIFIES 0x500200 (HouseClass::WhereToGo),
// VERIFIES 0x4FFB20 (HouseClass::WhichZone),
// VERIFIES 0x4FD150 (HouseClass::RecalcCenter),
// VERIFIES 0x4FCE80 (HouseClass::SellWall) and
// VERIFIES 0x56BEC0 (MapClass::PlacePowerupCrate).
// Expected values worked out by hand from the pseudocode and the
// disassembly. Random results are compared with what the same seed gives
// the already pinned pieces (Randomizer, MapClass::GetRandomCoordsNear,
// Math::sin / cos); the base radius uses the game's own square root for the
// two distances (it is not exact).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "overlay/overlayclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestClamp()
{
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedMap = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	// Width 20, the visible part 6 x 5 at (2, 1). Usable (level 0):
	// 22 < x + y <= 34, x - y <= -5, y - x <= 15.
	map.MapRect = RectangleStruct{0, 0, 20, 20};
	map.VisibleRect = RectangleStruct{2, 1, 6, 5};

	CellStruct result;
	CellStruct cell{30, 20};
	// Past the right edge by 14 + 2: half of 16 along the row gives
	// (22, 28); below the bottom (50 > 34), eight steps up.
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: past the right edge and below the bottom", Same(result, 14, 20));

	// Past the left edge: (4 + 2 - 20 - 5 + 30) / 2 = 5 gives (10, 25);
	// one step up.
	cell = CellStruct{5, 30};
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: past the left edge (the half rounds toward zero)", Same(result, 9, 24));

	// On the top edge (22 is not above 22): one step down.
	cell = CellStruct{8, 14};
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: above the top", Same(result, 9, 15));

	// Between top and bottom: as it is.
	cell = CellStruct{10, 16};
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: a usable cell is answered as it is", Same(result, 10, 16));

	// A raised cell raises the top edge for itself: (9, 15) at level 3 is
	// not above 22 + 3, so it steps down to (10, 16) (off the test map,
	// level 0).
	world.At(9, 15).Level = 3;
	cell = CellStruct{9, 15};
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: the cell's level raises the top edge", Same(result, 10, 16));
	// A ramp counts one level more while it is near the top edge.
	world.At(9, 15).Level = 1;
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: level 1 leaves (9, 15) usable", Same(result, 9, 15));
	world.At(9, 15).SlopeIndex = 3;
	map.ClampToUsableArea(&result, &cell);
	Check("clamp: a ramp counts one more", Same(result, 10, 16));
	world.At(9, 15).Level = 0;
	world.At(9, 15).SlopeIndex = 0;

	map.MapRect = savedMap;
	map.VisibleRect = savedVisible;
}

// NearByLocation with the options most checks share: one cell, moving as
// speed type 2 (which the world lets walk on clear ground), any zone.
struct Search
{
	bool Alt = false;
	bool NoOverlay = false;
	bool SameLevel = false;
	bool Burrow = false;
	bool Bridges = true;
	bool SouthEast = false;
	bool Buildable = false;
	int Zone = -1;
	CellStruct CloseTo{0, 0};

	CellStruct From(int x, int y) const
	{
		CellStruct result{-1, -1};
		CellStruct const start{static_cast<short>(x), static_cast<short>(y)};
		CellStruct * const answered = MapClass::Instance.NearByLocation(result, start, 2, Zone, MovementZone::Normal,
			Alt, 1, 1, NoOverlay, SameLevel, Burrow, Bridges, CloseTo, SouthEast, Buildable);
		Check("nearby: answers its buffer", answered == &result);
		return result;
	}
};

// Blocks every cell within `radius` of (x, y).
void BlockAround(int x, int y, int radius)
{
	for (int dy = -radius; dy <= radius; ++dy) {
		for (int dx = -radius; dx <= radius; ++dx) {
			world.At(x + dx, y + dy).OccupationFlags = 1;
		}
	}
}

void TestNearBy()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
	Unsorted::CurrentFrame = 100;
	Search search;

	// The start itself when it is free.
	Check("nearby: a free start", Same(search.From(7, 7), 7, 7));

	// A blocked start: the eight cells around it, in the order top and
	// bottom of each column from the west, then west and east; the frame
	// number picks (100 % 8 = 4).
	world.At(7, 7).OccupationFlags = 1;
	Check("nearby: frame 100 picks the fifth of ring 1", Same(search.From(7, 7), 8, 6));
	Unsorted::CurrentFrame = 101;
	Check("nearby: frame 101 the sixth", Same(search.From(7, 7), 8, 8));
	Unsorted::CurrentFrame = 102;
	Check("nearby: frame 102 the seventh", Same(search.From(7, 7), 6, 7));
	Unsorted::CurrentFrame = 103;
	Check("nearby: frame 103 the eighth", Same(search.From(7, 7), 8, 7));
	Unsorted::CurrentFrame = 104;
	Check("nearby: frame 104 the first", Same(search.From(7, 7), 6, 6));
	Unsorted::CurrentFrame = 105;
	Check("nearby: frame 105 the second", Same(search.From(7, 7), 6, 8));
	Unsorted::CurrentFrame = 100;

	// A cell to stay close to: the nearest, the first of equals.
	search.CloseTo = CellStruct{10, 7};
	Check("nearby: the nearest to a cell", Same(search.From(7, 7), 8, 7));
	search.CloseTo = CellStruct{7, 4};
	Check("nearby: the nearest to another", Same(search.From(7, 7), 7, 6));
	search.CloseTo = CellStruct{7, 7};
	Check("nearby: of equally near ones the first listed", Same(search.From(7, 7), 7, 6));
	search.CloseTo = CellStruct{0, 0};

	// South-east only: the bottom row without its first cell and the east
	// column; the start itself is never looked at.
	search.SouthEast = true;
	Check("nearby: south-east only, of three (100 % 3 = 1)", Same(search.From(7, 7), 8, 8));
	Unsorted::CurrentFrame = 101;
	Check("nearby: south-east only, the third is the east cell", Same(search.From(7, 7), 8, 7));
	Unsorted::CurrentFrame = 99;
	Check("nearby: south-east only, the first is below the start", Same(search.From(7, 7), 7, 8));
	world.At(7, 7).OccupationFlags = 0;
	Check("nearby: south-east only never answers a free start", !Same(search.From(7, 7), 7, 7));
	world.At(7, 7).OccupationFlags = 1;
	search.SouthEast = false;
	Unsorted::CurrentFrame = 100;

	// The zone: 0xFFFF reads as any; a zone no cell is in finds nothing.
	world.At(7, 7).OccupationFlags = 0;
	search.Zone = 0xFFFF;
	Check("nearby: zone 0xFFFF is any zone", Same(search.From(7, 7), 7, 7));
	search.Zone = 12345;
	Check("nearby: nothing found answers the zero cell", Same(search.From(7, 7), 0, 0));
	search.Zone = -1;

	// One free cell in ring 1 and one in ring 2.
	BlockAround(7, 7, 2);
	world.At(8, 7).OccupationFlags = 0;
	world.At(5, 7).OccupationFlags = 0;
	Check("nearby: the first ring with a place ends the search", Same(search.From(7, 7), 8, 7));

	// Options that refuse the ring 1 cell, so the ring 2 cell is answered.
	world.At(8, 7).OverlayTypeIndex = 3;
	search.NoOverlay = true;
	Check("nearby: no overlay", Same(search.From(7, 7), 5, 7));
	search.NoOverlay = false;
	world.At(8, 7).OverlayTypeIndex = -1;

	world.At(8, 7).Level = 2;
	search.SameLevel = true;
	Check("nearby: two levels up is not the same level", Same(search.From(7, 7), 5, 7));
	world.At(8, 7).Level = 1;
	Check("nearby: one level up is", Same(search.From(7, 7), 8, 7));
	// A bridge head counts as standing four levels up (its deck): from
	// the ground it is not on the same level.
	world.At(8, 7).Level = 0;
	world.At(8, 7).Flags = 0x100;
	Check("nearby: a bridge head is four levels up from the ground", Same(search.From(7, 7), 5, 7));
	search.SameLevel = false;
	search.Bridges = false;
	Check("nearby: bridge heads refused", Same(search.From(7, 7), 5, 7));
	search.Bridges = true;
	// From a bridge head asked for on the bridge (`alt`), the start counts
	// four levels up too: the next bridge head is on its level, the ground
	// (every other cell) is not.
	search.SameLevel = true;
	search.Alt = true;
	world.At(7, 7).Flags = 0x100;
	world.At(7, 7).AltOccupationFlags = 1;
	Check("nearby: bridge head to bridge head", Same(search.From(7, 7), 8, 7));
	world.At(8, 7).Flags = 0;
	Check("nearby: from a bridge no ground cell is on the same level", Same(search.From(7, 7), 0, 0));
	world.At(7, 7).Flags = 0;
	world.At(7, 7).AltOccupationFlags = 0;
	search.Alt = false;
	search.SameLevel = false;

	world.At(8, 7).SlopeIndex = 2;
	search.Burrow = true;
	Check("nearby: a ramp cannot be burrowed into", Same(search.From(7, 7), 5, 7));
	search.Burrow = false;
	search.Buildable = true;
	Check("nearby: nor built on", Same(search.From(7, 7), 5, 7));
	world.At(8, 7).SlopeIndex = 0;
	world.At(8, 7).Passability = 1;
	Check("nearby: impassable ground cannot be built on", Same(search.From(7, 7), 5, 7));
	search.Buildable = false;
	Check("nearby: but without the option it is a place", Same(search.From(7, 7), 8, 7));
	world.At(8, 7).Passability = 0;

	// A place behind higher ground (the cell south-east of it two levels
	// up) is listed but does not end the search; a place in sight is
	// preferred.
	world.At(9, 8).Level = 2;
	Check("nearby: a hidden place is passed over for one in sight", Same(search.From(7, 7), 5, 7));
	// With nothing in sight the hidden one is answered. (The usable area
	// is cut down to the test map for this, so that the free cells off it
	// do not count: 4 < x + y <= 26, x - y < 4, y - x < 6.)
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	MapClass::Instance.VisibleRect = RectangleStruct{-1, 0, 5, 10};
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if (x != 8 || y != 7) {
				world.At(x, y).OccupationFlags = 1;
			}
		}
	}
	Check("nearby: only a hidden place", Same(search.From(7, 7), 8, 7));
	// On a bridge (`alt`) sight does not matter for ending the search.
	search.Alt = true;
	Check("nearby: alt", Same(search.From(7, 7), 8, 7));
	search.Alt = false;
	world.At(8, 7).OccupationFlags = 1;
	Check("nearby: no place at all", Same(search.From(7, 7), 0, 0));
	MapClass::Instance.VisibleRect = savedVisible;
	world.At(9, 8).Level = 0;

	// At most 24 places: every cell hidden (the ground rises toward the
	// south-east), ring 1 without its first cell gives 7, ring 2 gives 16,
	// the first of ring 3 is the 24th.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
			world.At(x, y).Level = static_cast<char>((x + y) / 2);
		}
	}
	world.At(7, 7).OccupationFlags = 1;
	world.At(6, 6).OccupationFlags = 1;
	Unsorted::CurrentFrame = 100; // 100 % 24 = 4: the fifth listed
	Check("nearby: 24 hidden places, the fifth", Same(search.From(7, 7), 8, 8));
	Unsorted::CurrentFrame = 119; // 119 % 24 = 23: the last
	Check("nearby: the 24th is the first of ring 3", Same(search.From(7, 7), 4, 4));
	Unsorted::CurrentFrame = 100;
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
}

void TestWhichZone()
{
	world.Reset();
	auto house = std::make_unique<HouseClass>();
	house->BaseCenter = CellStruct{7, 7}; // its centre is (1920, 1920, 0)
	house->Radius = 0x200;

	CheckIs("zone: the zero position", house->WhichZone(CoordStruct{0, 0, 0}), -1);
	CheckIs("zone: within the radius", house->WhichZone(CoordStruct{1920 + 400, 1920, 0}), 0);
	CheckIs("zone: beyond four times the radius", house->WhichZone(CoordStruct{1920 + 3000, 1920, 0}), -1);
	// By direction, as the comparisons are written: east, south and west
	// (facings 0x40, 0x80, 0xC0) are all zone 1; north (0) is zone 2;
	// just west of north (0xF8) is zone 4; zone 3 is never answered.
	CheckIs("zone: east", house->WhichZone(CoordStruct{2920, 1920, 0}), 1);
	CheckIs("zone: south", house->WhichZone(CoordStruct{1920, 2920, 0}), 1);
	CheckIs("zone: west", house->WhichZone(CoordStruct{920, 1920, 0}), 1);
	CheckIs("zone: north", house->WhichZone(CoordStruct{1920, 920, 0}), 2);
	CheckIs("zone: north by east", house->WhichZone(CoordStruct{2120, 920, 0}), 2);
	CheckIs("zone: north by west", house->WhichZone(CoordStruct{1720, 920, 0}), 4);

	// The spawn cell stands in for an unset centre.
	house->BaseCenter = CellStruct{0, 0};
	house->BaseSpawnCell = CellStruct{7, 7};
	CheckIs("zone: the spawn cell as the centre", house->WhichZone(CoordStruct{2920, 1920, 0}), 1);
	// No centre at all: the zero position is the centre.
	house->BaseSpawnCell = CellStruct{0, 0};
	CheckIs("zone: without a centre distances are from the zero position", house->WhichZone(CoordStruct{300, 300, 0}), 0);
}

// The direction RandomCellInZone draws for a zone, and the point it gives,
// from the pinned pieces.
CoordStruct ExpectedInZone(Randomizer & random, CoordStruct const & from, int radius, unsigned middle)
{
	int const distance = random.RandomRanged(radius, radius * 2);
	unsigned const word = static_cast<unsigned>(random.Random());
	unsigned value = (word & 0x3FFF) | middle;
	value ^= (((value & 0xE000) - 1) ^ value) & 0xE000;
	short const facing = static_cast<short>(value);
	double const angle = FPU::Chop_Multiply(static_cast<double>(facing - 0x3FFF), -0x1.9222D989F5E57p-14);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y),
		FPU::Chop_Multiply(Math::sin(angle), static_cast<double>(distance))));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), static_cast<double>(distance)),
		static_cast<double>(from.X)));
	return CoordStruct{x, y, from.Z};
}

void TestRandomCell()
{
	world.Reset();
	auto house = std::make_unique<HouseClass>();
	house->BaseCenter = CellStruct{7, 7};
	CoordStruct const centre{1920, 1920, 0};
	Randomizer & random = ScenarioClass::Instance->Random;

	// Zone 0: a distance up to the radius (at least 0x300), then a random
	// point at that distance, centred on its cell.
	for (unsigned seed = 1; seed <= 20; ++seed) {
		random = Randomizer(seed);
		house->Radius = 0; // reads as 0x300
		int const distance = random.RandomRanged(0, 0x300);
		CoordStruct expected;
		MapClass::GetRandomCoordsNear(expected, centre, distance, true);
		Randomizer const after = random;
		random = Randomizer(seed);
		CellStruct got;
		Check("random cell: answers its buffer", house->RandomCellInZone(&got, 0) == &got);
		Check("random cell: zone 0", Same(got, expected.X / 256, expected.Y / 256));
		Check("random cell: zone 0 draws two numbers", random.Next1 == after.Next1 && random.Next2 == after.Next2);
	}

	// Zones 1 to 4: between the radius and twice the radius away, within
	// an eighth of a turn of north, east, south and west.
	static unsigned const Middle[5] = {0, 0, 0x4000, 0x8000, 0xC000};
	house->Radius = 0x300;
	for (int zone = 1; zone <= 4; ++zone) {
		for (unsigned seed = 1; seed <= 40; ++seed) {
			random = Randomizer(seed);
			CoordStruct const expected = ExpectedInZone(random, centre, 0x300, Middle[zone]);
			random = Randomizer(seed);
			CellStruct got;
			house->RandomCellInZone(&got, zone);
			Check("random cell: zones 1 to 4", Same(got, expected.X / 256, expected.Y / 256));
			// The geometry, by hand: the zone's direction dominates.
			int const dx = expected.X - centre.X;
			int const dy = expected.Y - centre.Y;
			int const along = zone == 1 ? -dy : zone == 2 ? dx : zone == 3 ? dy : -dx;
			int const across = (zone == 1 || zone == 3) ? dx : dy;
			Check("random cell: the point lies in the zone's quarter", along > 0 && along + 2 >= (across < 0 ? -across : across));
			int const squared = dx * dx + dy * dy;
			Check("random cell: between the radius and twice the radius", squared >= 0x2F0 * 0x2F0 && squared <= 0x610 * 0x610);
		}
	}

	// The radius is kept between 0x300 and 0x800.
	house->Radius = 0x5000;
	random = Randomizer(7u);
	CoordStruct const far = ExpectedInZone(random, centre, 0x800, 0x4000);
	random = Randomizer(7u);
	CellStruct got;
	house->RandomCellInZone(&got, 2);
	// East of the centre by 8 to 16 cells: outside the test map but
	// inside the usable area, so answered as it is.
	Check("random cell: the radius is capped at 0x800", Same(got, far.X / 256, far.Y / 256));
	house->Radius = 0x300;

	// Any other zone number is zone 0.
	random = Randomizer(11u);
	CellStruct base;
	house->RandomCellInZone(&base, 0);
	random = Randomizer(11u);
	house->RandomCellInZone(&got, 9);
	Check("random cell: another zone number is zone 0", got.X == base.X && got.Y == base.Y);
	random = Randomizer(11u);
	house->RandomCellInZone(&got, -1);
	Check("random cell: so is a negative one", got.X == base.X && got.Y == base.Y);

	// A cell outside the usable area is moved into it: with the centre at
	// the map's top corner, a point up the screen from it.
	house->BaseCenter = CellStruct{1, 1};
	bool moved = false;
	for (unsigned seed = 1; seed <= 60 && !moved; ++seed) {
		random = Randomizer(seed);
		CoordStruct const expected = ExpectedInZone(random, CoordStruct{384, 384, 0}, 0x300, 0);
		CellStruct const raw{static_cast<short>(expected.X / 256), static_cast<short>(expected.Y / 256)};
		if (MapClass::Instance.IsWithinUsableArea(raw, true)) {
			continue;
		}
		CellStruct inside;
		MapClass::Instance.ClampToUsableArea(&inside, &raw);
		random = Randomizer(seed);
		house->RandomCellInZone(&got, 1);
		Check("random cell: an unusable cell is moved into the usable area", got.X == inside.X && got.Y == inside.Y
			&& MapClass::Instance.IsWithinUsableArea(got, true));
		moved = true;
	}
	Check("random cell: (a seed gave an unusable cell)", moved);
}

void TestWhereToGo()
{
	world.Reset();
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	auto house = std::make_unique<HouseClass>();
	house->BaseCenter = CellStruct{7, 7};
	house->Radius = 0x300;
	Randomizer & random = ScenarioClass::Instance->Random;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{5 * 256 + 10, 6 * 256 + 200, 0};
	CellStruct const noPreference{0, 0};
	int const zoneType = MapClass::Instance.GetMovementZoneType(CellStruct{5, 6}, MovementZone::Normal, false);

	// A techno worth nothing in a fight goes to the base (zone 0).
	for (unsigned seed = 1; seed <= 10; ++seed) {
		random = Randomizer(seed);
		CellStruct zoneCell;
		house->RandomCellInZone(&zoneCell, 0);
		CellStruct expected;
		MapClass::Instance.NearByLocation(expected, zoneCell, 1, zoneType, MovementZone::Normal, false, 1, 1, false, false,
			false, true, noPreference, false, false);
		random = Randomizer(seed);
		CellStruct got;
		Check("where to go: answers its buffer", house->WhereToGo(&got, &unit) == &got);
		Check("where to go: a harmless techno goes to the base", got.X == expected.X && got.Y == expected.Y
			&& (got.X != 0 || got.Y != 0));
	}

	// One that is worth something goes to a random one of zones 1 to 4.
	class Armed : public FakeUnit
	{
	public:
		int GetAntiArmorValue() const override { return 5; }
	};
	Armed armed;
	armed.Type = &type;
	armed.Location = unit.Location;
	for (unsigned seed = 1; seed <= 10; ++seed) {
		random = Randomizer(seed);
		int const zone = random.RandomRanged(1, 4);
		CellStruct zoneCell;
		house->RandomCellInZone(&zoneCell, zone);
		CellStruct expected;
		MapClass::Instance.NearByLocation(expected, zoneCell, 1, zoneType, MovementZone::Normal, false, 1, 1, false, false,
			false, true, noPreference, false, false);
		random = Randomizer(seed);
		CellStruct got;
		house->WhereToGo(&got, &armed);
		Check("where to go: an armed techno goes to a random outer zone", got.X == expected.X && got.Y == expected.Y);
	}

	// The place must be in the movement zone of the techno's own cell.
	random = Randomizer(3u);
	CellStruct inner;
	house->WhereToGo(&inner, &unit);
	Check("where to go: a place in the techno's zone",
		MapClass::Instance.GetMovementZoneType(inner, MovementZone::Normal, false) == zoneType);
	// A techno on a cell without a zone (the rim, outside the map for the
	// zone code) hands on zone 0xFFFF, which the search reads as any zone.
	int const rimZone = MapClass::Instance.GetMovementZoneType(CellStruct{0, 5}, MovementZone::Normal, false);
	CheckIs("where to go: (the rim has no zone)", rimZone, 0xFFFF);
	unit.Location = CoordStruct{0 * 256 + 128, 5 * 256 + 128, 0};
	random = Randomizer(3u);
	CellStruct got{5, 5};
	house->WhereToGo(&got, &unit);
	Check("where to go: from a cell without a zone any zone will do", got.X == inner.X && got.Y == inner.Y);

	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
}

struct Site : FakeBuilding
{
	Site(BuildingTypeClass * type, int x, int y)
	{
		Type = type;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		Health = 100;
	}
	~Site() override { Retire(*this); } // the destructor is real (tests/fakes.h)
};

void TestRecalcCenter()
{
	world.Reset();
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	static HouseTypeClass country;
	static BuildingTypeClass cheap;
	static BuildingTypeClass dear;
	cheap.Cost = 500;
	cheap.AntiAirValue = 1;
	cheap.AntiArmorValue = 2;
	cheap.AntiInfantryValue = 3;
	dear.Cost = 1500;
	dear.AntiAirValue = 10;
	dear.AntiArmorValue = 20;
	dear.AntiInfantryValue = 30;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	Unsorted::CurrentFrame = 100;

	// No buildings counted: everything is cleared and left so.
	house->BaseSpawnCell = CellStruct{3, 3};
	house->Radius = 999;
	house->ZoneInfos[2].Armor = 5;
	house->OwnedBuildings = 0;
	house->RecalcCenter();
	Check("center: nothing owned clears", Same(house->BaseSpawnCell, 0, 0) && house->Radius == 0
		&& house->ZoneInfos[2].Armor == 0);

	// Buildings counted but none listed: the radius is 0x200.
	house->OwnedBuildings = 2;
	house->RecalcCenter();
	Check("center: no building listed", Same(house->BaseSpawnCell, 0, 0) && house->Radius == 0x200);

	// One building of 500 (a weight of 1): its cell, the least radius, no
	// zone sums.
	Site west(&cheap, 3, 8);
	Site east(&dear, 13, 8);
	Site stored(&dear, 1, 1);
	stored.InLimbo = true;
	Site dead(&dear, 1, 1);
	dead.Health = 0;
	BuildingClass * list[5] = {&west, nullptr, &stored, &dead, &east};
	house->Buildings.Items = list;
	house->Buildings.Capacity = 5;
	house->Buildings.Count = 4;
	house->RecalcCenter();
	Check("center: one building", Same(house->BaseSpawnCell, 3, 8) && house->Radius == 0x200
		&& house->ZoneInfos[0].Armor == 0 && house->ZoneInfos[1].Armor == 0);

	// Two: the dear one (1500: weight 2) pulls the centre its way. X: (896
	// + 2 * 3456) / 3 = 2602, cell 10; Y 2176, cell 8. The radius: the two
	// distances from the centre of cell (10, 8) (1792 and 768) over the
	// summed weights, 853. The cheap one is beyond the radius to the west
	// (zone 1 as the comparisons stand), the dear one within it (zone 0).
	house->Buildings.Count = 5;
	house->RecalcCenter();
	Check("center: the weighted middle", Same(house->BaseSpawnCell, 10, 8));
	int const radius = (FPU::Ftol(Math::sqrt(1792.0 * 1792.0)) + FPU::Ftol(Math::sqrt(768.0 * 768.0))) / 3;
	Check("center: (the game's root is close to the true one)", radius >= 852 && radius <= 853);
	CheckIs("center: the radius", house->Radius, radius);
	Check("center: the zone sums", house->ZoneInfos[1].Aircraft == 1 && house->ZoneInfos[1].Armor == 2
		&& house->ZoneInfos[1].Infantry == 3 && house->ZoneInfos[0].Aircraft == 10 && house->ZoneInfos[0].Armor == 20
		&& house->ZoneInfos[0].Infantry == 30);
	Check("center: the other zones stay empty", house->ZoneInfos[2].Armor == 0 && house->ZoneInfos[3].Armor == 0
		&& house->ZoneInfos[4].Armor == 0);

	// LIBRARY Delta6 IgnoreForBaseCenter= (Phobos 0.5): a building of such
	// a type left out (Delta 5: counted). Delta 4 and later leave out
	// buildings off the map, so these stand on cells the test map's
	// rectangle (4 by 11) holds.
	{
		BuildingTypeClass & aside = *new BuildingTypeClass("D6TASIDE"); // kept
		aside.Cost = 1500;
		Site near(&cheap, 5, 6);
		Site far(&aside, 9, 8);
		BuildingClass * mine[2] = {&near, &far};
		house->Buildings.Items = mine;
		house->Buildings.Capacity = 2;
		house->Buildings.Count = 2;
		CCINIClass ini;
		ini.WriteString("D6TASIDE", "IgnoreForBaseCenter", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_Techno_Type(&aside, &ini);
		house->RecalcCenter();
		// X: (1408 + 2 x 2432) / 3 = 2090, cell 8; Y: (1664 + 2 x 2176) / 3
		// = 2005, cell 7.
		Check("center: Delta5, IgnoreForBaseCenter= not read", Same(house->BaseSpawnCell, 8, 7));
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Techno_Type(&aside, &ini);
		house->RecalcCenter();
		Check("center: IgnoreForBaseCenter=yes leaves it out", Same(house->BaseSpawnCell, 5, 6) && house->Radius == 0x200);
		Library::Clear();
		house->Buildings.Items = list;
		house->Buildings.Capacity = 5;
		house->Buildings.Count = 5;
		house->RecalcCenter();
	}

	// A set BaseCenter is what the radius and the zones are measured from;
	// the spawn cell is still worked out.
	house->BaseCenter = CellStruct{3, 8};
	house->RecalcCenter();
	int const fromWest = (FPU::Ftol(Math::sqrt(0.0)) + FPU::Ftol(Math::sqrt(2560.0 * 2560.0))) / 3;
	Check("center: measured from a set BaseCenter", Same(house->BaseSpawnCell, 10, 8) && house->Radius == fromWest
		&& house->ZoneInfos[0].Armor == 2 && house->ZoneInfos[1].Armor == 20);

	house->Buildings.Items = nullptr;
	house->Buildings.Capacity = 0;
	house->Buildings.Count = 0;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;
}

void TestSellWall()
{
	world.Reset();
	World::Forget();
	static OverlayTypeClass overlays[4];
	static OverlayTypeClass * overlayItems[4] = {&overlays[0], &overlays[1], &overlays[2], &overlays[3]};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 4);
	overlays[1].Wall = true;
	overlays[3].Wall = true;
	static BuildingTypeClass other;
	static BuildingTypeClass wallType;
	static BuildingTypeClass * buildingItems[2] = {&other, &wallType};
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildingItems, 2);
	wallType.ToOverlay = &overlays[1];
	wallType.Cost = 100;
	static HouseTypeClass country;
	auto seller = std::make_unique<HouseClass>();
	auto owner = std::make_unique<HouseClass>();
	seller->Type = &country;
	owner->Type = &country;
	seller->ArrayIndex = 0;
	owner->ArrayIndex = 1;
	HouseClass * houses[2] = {seller.get(), owner.get()};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0; // the campaign: human or in the player's control
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	seller->Balance = 1000;

	CellClass & cell = world.At(6, 6);
	CellStruct const at{6, 6};
	auto const wall = [&cell]() {
		cell.OverlayTypeIndex = 1;
		cell.OverlayData = 0x23;
		cell.WallOwnerIndex = 1;
	};
	auto const stands = [&cell]() { return cell.OverlayTypeIndex == 1 && cell.OverlayData == 0x23 && cell.WallOwnerIndex == 1; };

	// The refusals.
	wall();
	seller->SellWall(at, true);
	Check("sell wall: the owner must be controlled by a human", stands());
	owner->IsInPlayerControl = true;
	cell.WallOwnerIndex = -1;
	seller->SellWall(at, true);
	Check("sell wall: a wall without an owner", cell.OverlayTypeIndex == 1);
	wall();
	cell.OverlayTypeIndex = 2;
	seller->SellWall(at, true);
	Check("sell wall: an overlay that is no wall", cell.OverlayTypeIndex == 2);
	cell.OverlayTypeIndex = 3;
	seller->SellWall(at, true);
	Check("sell wall: a wall no building type turns into", cell.OverlayTypeIndex == 3);
	cell.OverlayTypeIndex = -1;
	seller->SellWall(at, true);
	Check("sell wall: no overlay", cell.WallOwnerIndex == 1);
	wall();
	wallType.Unsellable = true;
	seller->SellWall(at, true);
	Check("sell wall: an unsellable type", stands());
	wallType.Unsellable = false;
	// The zero cell is refused before anything is looked at.
	CellClass & corner = world.At(0, 0);
	corner.OverlayTypeIndex = 1;
	corner.WallOwnerIndex = 1;
	seller->SellWall(CellStruct{0, 0}, true);
	Check("sell wall: the zero cell", corner.OverlayTypeIndex == 1);
	corner.OverlayTypeIndex = -1;
	corner.WallOwnerIndex = -1;

	// Sold: the overlay goes, the radar hears of the cell, and nothing is
	// refunded. The wall is another house's.
	World::Forget();
	seller->SellWall(at, true);
	Check("sell wall: the wall goes", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0 && cell.WallOwnerIndex == -1);
	Check("sell wall: the radar is told", World::RadarHas(6, 6));
	Check("sell wall: nothing is refunded", seller->Balance == 1000 && owner->Balance == 0);

	// Outside the campaign only IsHumanPlayer counts.
	SessionClass::Instance.GameMode = 3;
	wall();
	seller->SellWall(at, true);
	Check("sell wall: in a network game the player's control is not enough", stands());
	owner->IsHumanPlayer = true;
	HouseClass::CurrentPlayer = seller.get();
	seller->SellWall(at, false);
	Check("sell wall: a human's wall, sold aloud by the player", cell.OverlayTypeIndex == -1);

	World::Forget();
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	world.Reset();
}

void TestPowerupCrate()
{
	world.Reset();
	World::Forget();
	MapClass & map = MapClass::Instance;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	static OverlayTypeClass crateType;
	static OverlayTypeClass other;
	static OverlayTypeClass * overlayItems[2] = {&crateType, &other};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 2);
	crateType.ArrayIndex = 0;
	other.ArrayIndex = 1;
	world.Rules.WoodCrateImg = &crateType;
	world.Rules.WaterCrateImg = &crateType;
	world.Rules.CrateRegen = 1.0;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
	}
	int const savedOverlays = OverlayClass::Array.Count;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;

	// The place found has an overlay already: the crate cannot be put.
	world.At(7, 7).OverlayTypeIndex = 1;
	Check("crate: a place that has an overlay", !map.PlacePowerupCrate(CellStruct{7, 7}, 3));
	Check("crate: no crate is used for it", map.Crates[0].Location.X == 0 && map.Crates[0].Location.Y == 0
		&& world.At(7, 7).OverlayData == 0);
	world.At(7, 7).OverlayTypeIndex = -1;

	// Every crate in use: nothing is put.
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{1, 1};
	}
	Check("crate: all 256 crates in use", !map.PlacePowerupCrate(CellStruct{7, 7}, 3) && world.At(7, 7).OverlayTypeIndex == -1);
	// The first free one is taken: here the 201st.
	map.Crates[200].Location = CellStruct{0, 0};
	Check("crate: put", map.PlacePowerupCrate(CellStruct{7, 7}, 3));
	Check("crate: the first crate that lies nowhere holds it", map.Crates[200].Location.X == 7
		&& map.Crates[200].Location.Y == 7);
	// (Whether the cell shows the overlay is OverlayClass::Mark's doing,
	// which is not this function's.)
	Check("crate: the powerup's number as the overlay's frame", world.At(7, 7).OverlayData == 3);
	Check("crate: an overlay object was made", OverlayClass::Array.Count == savedOverlays + 1);
	// Powerup 0x14 leaves the frame alone.
	map.Crates[5].Location = CellStruct{0, 0};
	world.At(9, 9).OverlayData = 0x55;
	Check("crate: another", map.PlacePowerupCrate(CellStruct{9, 9}, 0x14));
	Check("crate: the first free crate again", map.Crates[5].Location.X == 9 && map.Crates[5].Location.Y == 9);
	Check("crate: powerup 0x14 does not set the frame", world.At(9, 9).OverlayData == 0x55);
	world.At(9, 9).OverlayData = 0;

	// The overlays made are taken off the map and deleted again.
	while (OverlayClass::Array.Count > savedOverlays) {
		OverlayClass * const overlay = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
		OverlayClass::Array.RemoveItem(OverlayClass::Array.Count - 1);
		delete overlay;
	}
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
		crate.CrateTimer = CDTimerClass{};
	}
	world.Rules.WoodCrateImg = nullptr;
	world.Rules.WaterCrateImg = nullptr;
	Unsorted::CurrentFrame = savedFrame;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	world.Reset();
	World::Forget();
}

// LIBRARY Delta4 SpawnsCrateN.Type=, .Weight= (Phobos 0.4): a warhead's
// crate, put as PlacePowerupCrate puts one (TestPowerupCrate's setup).
void TestDelta4Crates()
{
	world.Reset();
	World::Forget();
	MapClass & map = MapClass::Instance;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	static OverlayTypeClass crateType;
	static OverlayTypeClass * overlayItems[1] = {&crateType};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 1);
	crateType.ArrayIndex = 0;
	world.Rules.WoodCrateImg = &crateType;
	world.Rules.WaterCrateImg = &crateType;
	world.Rules.CrateRegen = 1.0;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
	}
	int const savedOverlays = OverlayClass::Array.Count;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;

	WarheadTypeClass * const armor = WarheadTypeClass::FindOrAllocate("W10MCRATEWH");
	WarheadTypeClass * const mixed = WarheadTypeClass::FindOrAllocate("W10MMIXEDWH");
	WarheadTypeClass * const odd = WarheadTypeClass::FindOrAllocate("W10MODDWH");
	CCINIClass rules;
	rules.WriteString("W10MCRATEWH", "SpawnsCrate.Type", "armor");
	rules.WriteString("W10MCRATEWH", "SpawnsCrate1.Type", "money");
	rules.WriteString("W10MCRATEWH", "SpawnsCrate1.Weight", "0");
	rules.WriteString("W10MMIXEDWH", "SpawnsCrate0.Type", "Speed");
	rules.WriteString("W10MMIXEDWH", "SpawnsCrate1.Type", "firepower");
	rules.WriteString("W10MMIXEDWH", "SpawnsCrate1.Weight", "3");
	rules.WriteString("W10MMIXEDWH", "SpawnsCrate3.Type", "money"); // after a gap: not read
	rules.WriteString("W10MODDWH", "SpawnsCrate0.Type", "sandwich");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (WarheadTypeClass * warhead : {armor, mixed, odd}) {
			Library::Delta4::Read_Warhead(warhead, &rules);
		}
	};
	CoordStruct const at{7 * 256 + 128, 7 * 256 + 128, 0};
	int const armorIndex = 9; // [Powerups] Armor

	read(Library::Id::Delta3);
	Check("delta3: SpawnsCrate not read", !Library::Delta4::Crate_Detonated(armor, at)
		&& map.Crates[0].Location.X == 0);
	read(Library::Id::Delta4);
	Check("delta4: a crate where it went off", Library::Delta4::Crate_Detonated(armor, at)
		&& map.Crates[0].Location.X == 7 && map.Crates[0].Location.Y == 7);
	Check("delta4: the alias SpawnsCrate.Type=armor, money weighing 0 never", world.At(7, 7).OverlayData == armorIndex);
	Check("delta4: none on a cell that holds a crate", !Library::Delta4::Crate_Detonated(armor, at)
		&& map.Crates[1].Location.X == 0);
	Check("delta4: an unknown powerup, none", !Library::Delta4::Crate_Detonated(odd, at));
	Randomizer random(7);
	int speed = 0;
	int firepower = 0;
	int others = 0;
	for (int n = 0; n < 400; ++n) {
		int const pick = Library::Delta4::Crate_Pick(mixed, random);
		if (pick == 10) {
			++speed;
		} else if (pick == 11) {
			++firepower;
		} else {
			++others;
		}
	}
	Check("delta4: by weight, 1 to 3, nothing past a gap", others == 0 && speed > 60 && speed < 140
		&& firepower > 260 && firepower < 340);

	Library::Clear();
	while (OverlayClass::Array.Count > savedOverlays) {
		OverlayClass * const overlay = OverlayClass::Array.Items[OverlayClass::Array.Count - 1];
		OverlayClass::Array.RemoveItem(OverlayClass::Array.Count - 1);
		delete overlay;
	}
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
		crate.CrateTimer = CDTimerClass{};
	}
	world.At(7, 7).OverlayData = 0;
	world.Rules.WoodCrateImg = nullptr;
	world.Rules.WaterCrateImg = nullptr;
	Unsorted::CurrentFrame = savedFrame;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
	world.Reset();
	World::Forget();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;

	TestClamp();
	TestNearBy();
	TestWhichZone();
	TestRandomCell();
	TestWhereToGo();
	TestRecalcCenter();
	TestSellWall();
	TestPowerupCrate();
	TestDelta4Crates();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
