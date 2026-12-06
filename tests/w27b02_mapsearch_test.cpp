// Three MapClass searches without a caller in the executable, on the wave
// 10a ground (16 x 16 cells, MapRect width 4, height 11). Expected values by
// hand from the disassembly; the converted callees (OccupationBitOfPosition,
// GetTargetCell, IsSpotFree, CoordinatesLegal, GetCellAt, the cell walk,
// DistanceFrom3D, Math::Length) are verified elsewhere, and distances are
// chosen as whole square roots.
// - IsSpotFreeAt (0x4ACA90, ret 8): `alt` pushed first, the bit of the
//   first argument (0x4810A0 reads the position in ECX and pops nothing),
//   the cell under the same argument; IsSpotFree(bit, alt) answered.
// - NearestObject (0x56C210): the cell under the coordinates (divided by
//   256 toward zero) and its eight neighbours in the order (0,0) (-1,0)
//   (1,0) (0,-1) (0,1) (-1,1) (1,1) (1,-1) (-1,-1); a cell off the map
//   skipped; a missing one is InvalidCell (its MapCoords set); every
//   object on the cell's list but a techno (flag bit 0) not the player's
//   and cloaked (CloakState 2); a building (slot 11 = 6) measured from the
//   neighbour cell's centre at height 0 and passed over beyond 181, the
//   rest from slot 18; the first nearest kept; none when the nearest is
//   beyond 181.
// - AssignWallOwners (0x5855A0): the cell walk reset in line; for every
//   cell with an overlay whose type is a Wall, the distance of every
//   building of the array (count read each step) to the cell asked first,
//   then the first nearest that is alive, on the map and owned by a
//   WallOwner country gives its owner's ArrayIndex to WallOwnerIndex
//   (+0x50); none leaves the cell as it was.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "housetype/housetypeclass.h"
#include "overlaytype/overlaytypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

int const Base = 5 * 256; // the lepton origin of cell 5

// --- 0x4ACA90 ---------------------------------------------------------------

// VERIFIES 0x4ACA90
void TestIsSpotFreeAt()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	CellClass & east = world.At(6, 5);
	CoordStruct const northEast{Base + 0xC0, Base + 0x40, 0}; // bit 2
	CoordStruct const southEast{Base + 0xC0, Base + 0xC0, 0}; // bit 4
	CoordStruct const middle{Base + 0x80, Base + 0x80, 0};    // bit 0

	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0;
	Check("spot: free", MapClass::IsSpotFreeAt(northEast, false));
	cell.OccupationFlags = 1u << 2;
	Check("spot: its bit taken", !MapClass::IsSpotFreeAt(northEast, false));
	Check("spot: alt reads the other flags", MapClass::IsSpotFreeAt(northEast, true));
	cell.AltOccupationFlags = 1u << 2;
	Check("spot: alt, its bit taken", !MapClass::IsSpotFreeAt(northEast, true));
	cell.OccupationFlags = 0;
	Check("spot: without alt, the ground's flags", MapClass::IsSpotFreeAt(northEast, false));
	cell.AltOccupationFlags = 0;

	cell.OccupationFlags = 1u << 4;
	Check("spot: the south-east bit taken", !MapClass::IsSpotFreeAt(southEast, false));
	Check("spot: another bit taken does not matter", MapClass::IsSpotFreeAt(northEast, false));
	cell.OccupationFlags = 0;
	Check("spot: the middle is never free", !MapClass::IsSpotFreeAt(middle, false)
		&& !MapClass::IsSpotFreeAt(middle, true));

	// The bit and the cell come from the same coordinates: the cell east
	// of it, its south-west spot (bit 3).
	CoordStruct const eastSouthWest{6 * 256 + 0x40, Base + 0xC0, 0};
	cell.OccupationFlags = 0xFF;
	east.OccupationFlags = 0;
	Check("spot: the cell under the coordinates", MapClass::IsSpotFreeAt(eastSouthWest, false));
	east.OccupationFlags = 1u << 3;
	Check("spot: its south-west bit", !MapClass::IsSpotFreeAt(eastSouthWest, false));
	east.OccupationFlags = ~(1u << 3);
	Check("spot: only that bit", MapClass::IsSpotFreeAt(eastSouthWest, false));
	cell.OccupationFlags = 0;
	east.OccupationFlags = 0;
}

// --- 0x56C210 ---------------------------------------------------------------

// Something on a cell that is not a techno: slot 18 answers At (counted),
// slot 11 the kind given.
struct Thing : FakeObject
{
	explicit Thing(CoordStruct at, AbstractType kind = AbstractType::Terrain) : FakeObject(kind), At(at)
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlags & ~static_cast<unsigned char>(AbstractFlag::Techno));
	}
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		++Asked;
		*coords = At;
		return coords;
	}
	CoordStruct At;
	mutable int Asked = 0;
};

// A techno: slot 18 answers At (counted), slot 11 the kind given.
struct Body : FakeTechno
{
	explicit Body(CoordStruct at, AbstractType kind = AbstractType::Unit) : FakeTechno(kind), At(at)
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlags | static_cast<unsigned char>(AbstractFlag::Techno));
		IsOwnedByCurrentPlayer = false;
		CloakState = 0;
	}
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		++Asked;
		*coords = At;
		return coords;
	}
	CoordStruct At;
	mutable int Asked = 0;
};

// The objects listed on a cell, in this order (made once, never freed).
void List(CellClass & cell, std::vector<ObjectClass *> const & objects)
{
	cell.FirstObject = nullptr;
	for (auto it = objects.rbegin(); it != objects.rend(); ++it) {
		(*it)->NextObject = cell.FirstObject;
		cell.FirstObject = *it;
	}
}

CoordStruct Plus(CoordStruct const & a, int x, int y, int z)
{
	return CoordStruct{a.X + x, a.Y + y, a.Z + z};
}

ObjectClass * Nearest(CoordStruct const & coords)
{
	return MapClass::Instance.NearestObject(coords);
}

// VERIFIES 0x56C210
void TestNearestObject()
{
	CoordStruct const p{Base + 0x80, Base + 0x80, 0}; // the centre of cell (5, 5)

	world.Reset();
	Check("nearest: nothing around", Nearest(p) == nullptr);

	// One object 50 away; two on one cell, the nearer wins whatever the
	// order.
	{
		world.Reset();
		Thing * const far = new Thing(Plus(p, 30, 40, 0));       // 50
		Thing * const near = new Thing(Plus(p, -18, 0, -24));    // 30
		List(world.At(5, 5), {far});
		Check("nearest: the one object", Nearest(p) == far);
		Check("nearest: its slot 18 asked once", far->Asked == 1);
		List(world.At(5, 5), {far, near});
		Check("nearest: the nearer, second on the list", Nearest(p) == near);
		List(world.At(5, 5), {near, far});
		Check("nearest: the nearer, first on the list", Nearest(p) == near);
	}

	// The order of the nine cells: one object on each, all 50 away; the
	// first cell in the table that still has one wins.
	{
		world.Reset();
		int const steps[9][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
		Thing * things[9];
		for (int i = 0; i < 9; ++i) {
			things[i] = new Thing(Plus(p, 0, -40, 30)); // 50 from p wherever listed
			List(world.At(5 + steps[i][0], 5 + steps[i][1]), {things[i]});
		}
		bool order = true;
		for (int i = 0; i < 9; ++i) {
			if (Nearest(p) != things[i]) {
				std::printf("FAIL nearest: step %d (%d, %d) not next\n", i, steps[i][0], steps[i][1]);
				order = false;
			}
			world.At(5 + steps[i][0], 5 + steps[i][1]).FirstObject = nullptr;
		}
		Check("nearest: the cells in the table's order", order);
		Check("nearest: a cell two away is not looked at", [&] {
			Thing * const two = new Thing(p);
			List(world.At(7, 5), {two});
			return Nearest(p) == nullptr;
		}());
		// A nearer one in a later cell wins over the first cell.
		Thing * const first = new Thing(Plus(p, 0, 50, 0));  // 50, cell (0,0)
		Thing * const later = new Thing(Plus(p, 0, 0, 49));   // 49, cell (-1,-1)
		world.Reset();
		List(world.At(5, 5), {first});
		List(world.At(4, 4), {later});
		Check("nearest: nearer beats first", Nearest(p) == later);
	}

	// 181 is near enough, 182 is not.
	{
		world.Reset();
		Thing * const edge = new Thing(Plus(p, 181, 0, 0));
		List(world.At(5, 5), {edge});
		Check("nearest: 181 away", Nearest(p) == edge);
		edge->At = Plus(p, 0, -182, 0);
		Check("nearest: 182 away is none", Nearest(p) == nullptr);
	}

	// A building is measured from the centre of the cell it is listed on,
	// at height 0, and its slot 18 is not asked.
	{
		world.Reset();
		CoordStruct const q{Base + 0x80 + 100, Base + 0x80, 0}; // 156 west of (6, 5)'s centre
		Body * const building = new Body(CoordStruct{0, 0, 0}, AbstractType::Building);
		Thing * const other = new Thing(Plus(q, 0, 0, 160));
		List(world.At(6, 5), {building});
		List(world.At(5, 5), {other});
		Check("building: the cell's centre, 156", Nearest(q) == building);
		Check("building: its slot 18 not asked", building->Asked == 0);
		other->At = Plus(q, 0, 0, 155);
		Check("building: something nearer", Nearest(q) == other);
		// Height counts (the centre is at 0).
		world.Reset();
		List(world.At(5, 5), {building});
		Check("building: 181 above the centre", Nearest(Plus(p, 0, 0, 181)) == building);
		Check("building: 182 above is passed over", Nearest(Plus(p, 0, 0, 182)) == nullptr);
	}

	// A cloaked techno not the player's is passed over.
	{
		world.Reset();
		Body * const hidden = new Body(Plus(p, 6, 8, 0)); // 10
		Body * const seen = new Body(Plus(p, 30, 0, 40)); // 50
		List(world.At(5, 5), {hidden, seen});
		hidden->CloakState = 2;
		Check("cloak: the cloaked enemy passed over", Nearest(p) == seen);
		Check("cloak: its slot 18 not asked", hidden->Asked == 0);
		hidden->IsOwnedByCurrentPlayer = true;
		Check("cloak: the player's own is seen", Nearest(p) == hidden);
		hidden->IsOwnedByCurrentPlayer = false;
		hidden->CloakState = 1;
		Check("cloak: cloaking is not cloaked", Nearest(p) == hidden);
		hidden->CloakState = 3;
		Check("cloak: uncloaking is not cloaked", Nearest(p) == hidden);
		hidden->CloakState = 2;
		hidden->AbstractFlags = static_cast<unsigned char>(hidden->AbstractFlags
			& ~static_cast<unsigned char>(AbstractFlag::Techno));
		Check("cloak: only with the techno flag", Nearest(p) == hidden);
	}

	// Cells off the map are skipped: around (2, 3), (1, 3) is not legal.
	{
		world.Reset();
		CoordStruct const r{2 * 256 + 0x80, 3 * 256 + 0x80, 0};
		Thing * const outside = new Thing(Plus(r, 3, 4, 0)); // 5
		Thing * const inside = new Thing(Plus(r, 30, 40, 0)); // 50
		List(world.At(1, 3), {outside});
		List(world.At(3, 3), {inside});
		Check("legal: the cell off the map is skipped", Nearest(r) == inside);
	}

	// Leptons to cells toward zero: x = -1 is in column 0, whose (1, -1)
	// neighbour (1, 4) is on the map (column -1's would be (0, 4), off it).
	{
		world.Reset();
		CoordStruct const s{-1, Base + 0x80, 0};
		Thing * const there = new Thing(Plus(s, 3, 0, 4)); // 5
		List(world.At(1, 4), {there});
		Check("toward zero: column 0's neighbour", Nearest(s) == there);
	}

	// A legal cell without a cell object reads InvalidCell's list, its
	// MapCoords set to the position.
	{
		world.Reset();
		std::size_t const index = 5 * 0x200 + 6;
		CellClass * const saved = world.Pointers[index];
		world.Pointers[index] = nullptr;
		Thing * const ghost = new Thing(Plus(p, 0, 0, 12));
		List(MapClass::InvalidCell, {ghost});
		MapClass::InvalidCell.MapCoords = CellStruct{0, 0};
		ObjectClass * const found = Nearest(p);
		Check("invalid cell: its list read", found == ghost);
		Check("invalid cell: its MapCoords the position", MapClass::InvalidCell.MapCoords.X == 6
			&& MapClass::InvalidCell.MapCoords.Y == 5);
		MapClass::InvalidCell.FirstObject = nullptr;
		world.Pointers[index] = saved;
	}
	world.Reset();
}

// --- 0x5855A0 ---------------------------------------------------------------

// A building standing at At (slot 18, counted); slot 18 may also shorten
// the building array (the count is read again each step).
struct Standing : FakeBuilding
{
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		++Asked;
		if (ShortenTo >= 0) {
			BuildingClass::Array.Count = ShortenTo;
		}
		*coords = At;
		return coords;
	}
	CoordStruct At{0, 0, 0};
	int ShortenTo = -1;
	mutable int Asked = 0;
};

CoordStruct CentreOf(int x, int y)
{
	CoordStruct centre;
	world.At(x, y).GetCoords(&centre);
	return centre;
}

// VERIFIES 0x5855A0
void TestAssignWallOwners()
{
	world.Reset();
	MapClass & map = MapClass::Instance;

	// The fixture's walk visits (5, 5), (8, 8) and (6, 6), not (0, 0).
	{
		bool seen55 = false;
		bool seen88 = false;
		bool seen66 = false;
		bool seen00 = false;
		map.CellIteratorReset();
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
			seen55 |= cell == &world.At(5, 5);
			seen88 |= cell == &world.At(8, 8);
			seen66 |= cell == &world.At(6, 6);
			seen00 |= cell == &world.At(0, 0);
		}
		Check("walls: the fixture's walk", seen55 && seen88 && seen66 && !seen00);
	}

	OverlayTypeClass * const wall = new OverlayTypeClass;
	OverlayTypeClass * const ore = new OverlayTypeClass;
	wall->Wall = true;
	ore->Wall = false;
	OverlayTypeClass * overlays[2] = {ore, wall};
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlays, 2);

	HouseTypeClass * const builder = new HouseTypeClass;
	HouseTypeClass * const other = new HouseTypeClass;
	builder->WallOwner = true;
	other->WallOwner = false;
	HouseClass * const red = new HouseClass;
	HouseClass * const blue = new HouseClass;
	HouseClass * const grey = new HouseClass;
	red->Type = builder;
	blue->Type = builder;
	grey->Type = other;
	red->ArrayIndex = 3;
	blue->ArrayIndex = 5;
	grey->ArrayIndex = 7;

	auto stand = [](HouseClass * owner, CoordStruct at) {
		Standing * const building = new Standing;
		building->Owner = owner;
		building->At = at;
		building->IsAlive = true;
		building->IsOnMap = true;
		return building;
	};
	auto fresh = [&] {
		world.Reset();
		world.At(5, 5).OverlayTypeIndex = 1;  // a wall
		world.At(8, 8).OverlayTypeIndex = 1;  // a wall
		world.At(6, 6).OverlayTypeIndex = 0;  // not a wall
		world.At(0, 0).OverlayTypeIndex = 1;  // a wall off the walk
		world.At(6, 6).WallOwnerIndex = 42;
		world.At(5, 5).WallOwnerIndex = 42;
		world.At(8, 8).WallOwnerIndex = 42;
	};
	CoordStruct const c55 = CentreOf(5, 5);
	CoordStruct const c88 = CentreOf(8, 8);

	// The nearest eligible building's owner, for each wall.
	{
		fresh();
		Standing * const redNear55 = stand(red, Plus(c55, 30, 40, 0));    // 50 from (5,5)
		Standing * const blueNear88 = stand(blue, Plus(c88, 0, 60, 80));   // 100 from (8,8)
		Standing * const dead = stand(blue, Plus(c55, 3, 4, 0));           // 5 from (5,5), dead
		dead->IsAlive = false;
		BuildingClass * items[3] = {dead, redNear55, blueNear88};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 3);
		map.AssignWallOwners();
		Check("walls: (5, 5) to the red house", world.At(5, 5).WallOwnerIndex == 3);
		Check("walls: (8, 8) to the blue house", world.At(8, 8).WallOwnerIndex == 5);
		Check("walls: not a wall, unchanged", world.At(6, 6).WallOwnerIndex == 42);
		Check("walls: off the walk, unchanged", world.At(0, 0).WallOwnerIndex == -1);
		// Every building's distance is asked for each of the two walls,
		// eligible or not.
		Check("walls: the distance of every building asked per wall", dead->Asked == 2 && redNear55->Asked == 2
			&& blueNear88->Asked == 2);
	}

	// Not on the map, or a country that is not a WallOwner: passed over.
	{
		fresh();
		Standing * const lifted = stand(blue, Plus(c55, 0, 3, 4));         // 5, not on the map
		lifted->IsOnMap = false;
		Standing * const grey55 = stand(grey, Plus(c55, 0, 0, 10));        // 10, not a WallOwner
		Standing * const redFar = stand(red, Plus(c55, 0, 600, 800));      // 1000
		BuildingClass * items[3] = {lifted, grey55, redFar};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 3);
		map.AssignWallOwners();
		Check("walls: however far, the only eligible one", world.At(5, 5).WallOwnerIndex == 3
			&& world.At(8, 8).WallOwnerIndex == 3);
	}

	// Equal distances: the first in the array.
	{
		fresh();
		Standing * const blueFirst = stand(blue, Plus(c55, 0, 30, 40));    // 50
		Standing * const redSecond = stand(red, Plus(c55, 40, 0, 30));     // 50
		BuildingClass * items[2] = {blueFirst, redSecond};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 2);
		map.AssignWallOwners();
		Check("walls: the first of equal ones", world.At(5, 5).WallOwnerIndex == 5);
		BuildingClass * swapped[2] = {redSecond, blueFirst};
		LentArray<BuildingClass *> lentSwapped(BuildingClass::Array, swapped, 2);
		fresh();
		map.AssignWallOwners();
		Check("walls: the first of equal ones, swapped", world.At(5, 5).WallOwnerIndex == 3);
	}

	// No eligible building, or none at all: the walls as they were.
	{
		fresh();
		Standing * const grey55 = stand(grey, Plus(c55, 0, 0, 10));
		BuildingClass * items[1] = {grey55};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 1);
		map.AssignWallOwners();
		Check("walls: no eligible building", world.At(5, 5).WallOwnerIndex == 42 && world.At(8, 8).WallOwnerIndex == 42);
		LentArray<BuildingClass *> none(BuildingClass::Array, items, 0);
		fresh();
		map.AssignWallOwners();
		// (Asked once per wall by the first run, not at all by this one.)
		Check("walls: no building", world.At(5, 5).WallOwnerIndex == 42 && world.At(8, 8).WallOwnerIndex == 42
			&& grey55->Asked == 2);
	}

	// The count is read again each step: the first building's distance
	// shortens the array to one, so the second is never looked at.
	{
		fresh();
		Standing * const redFar = stand(red, Plus(c55, 0, 600, 800));      // 1000
		Standing * const blueNear = stand(blue, Plus(c55, 3, 4, 0));       // 5
		redFar->ShortenTo = 1;
		BuildingClass * items[2] = {redFar, blueNear};
		LentArray<BuildingClass *> lent(BuildingClass::Array, items, 2);
		map.AssignWallOwners();
		Check("walls: the count read each step", world.At(5, 5).WallOwnerIndex == 3 && blueNear->Asked == 0);
	}
	world.Reset();
}

} // namespace

int main()
{
	World theWorld;
	worldPointer = &theWorld;
	RulesToTheEnd();
	TestIsSpotFreeAt();
	TestNearestObject();
	TestAssignWallOwners();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
