// ScenarioClass::PlaceNear: an object unlimboed on a cell, or failing that
// on rings of cells around it (wave 12b, upper range).
// VERIFIES 0x688ED0
//
// Expected values by hand from the disassembly. The random directions and
// jitters are read from a copy of Scenario's randomizer drawn in the order
// the function draws (that order is what is checked; the cells follow from
// it by hand). The world is the 16 x 16 one of wave 10a, where every cell
// but (0, 0) is in the usable area.
#include "w10a_world.h"

#include "ground/groundtype.h"
#include "infantry/infantryclass.h"
#include "library/library.h"
#include "infantrytype/infantrytypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

// Records each cell it is unlimboed on; succeeds on Goal, or anywhere
// when Anywhere is set (and Tries is under Limit).
template<class Base>
class Mover : public Base
{
public:
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		Tried.push_back(CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
		Coords.push_back(coords);
		Facings.push_back(facing);
		if (Anywhere) {
			return true;
		}
		return coords.X / 256 == Goal.X && coords.Y / 256 == Goal.Y;
	}
	std::vector<CellStruct> Tried;
	std::vector<CoordStruct> Coords;
	std::vector<DirType> Facings;
	CellStruct Goal{-1, -1};
	bool Anywhere = false;
};

using Tank = Mover<FakeUnit>;
using Rifle = Mover<FakeInfantry>;

World * map = nullptr;

int const OffsetX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
int const OffsetY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

Randomizer & Random()
{
	return ScenarioClass::Instance->Random;
}

void Bounds(int left, int top, int width, int height)
{
	MapClass::Instance.MapCoordBounds = LTRBStruct{left, top, width, height};
}

// Puts `techno` alone on cell (x, y), at its centre.
void Stand(TechnoClass & techno, int x, int y)
{
	techno.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	techno.NextObject = nullptr;
	map->At(x, y).FirstObject = &techno;
}

void Clear(int x, int y)
{
	map->At(x, y).FirstObject = nullptr;
}

void TestFreeCell()
{
	Bounds(0, 0, 16, 16);
	Tank tank;
	tank.Anywhere = true;
	Randomizer const before = Random();
	Check("free: placed", ScenarioClass::PlaceNear(&tank, CellStruct{5, 6}, 0));
	Check("free: once, on the cell", tank.Tried.size() == 1 && Is(tank.Tried[0], 5, 6));
	Check("free: at the centre on the ground",
		tank.Coords[0].X == 5 * 256 + 128 && tank.Coords[0].Y == 6 * 256 + 128 && tank.Coords[0].Z == 0);
	Check("free: facing 0", tank.Facings[0] == static_cast<DirType>(0));
	Randomizer copy = before;
	Check("free: no random draw", copy.Random() == Random().Random());

	// Higher ground: the floor's height there.
	map->At(7, 7).Level = 2;
	Tank high;
	high.Anywhere = true;
	ScenarioClass::PlaceNear(&high, CellStruct{7, 7}, 0);
	CheckIs("free: the floor's height", high.Coords[0].Z, MapClass::Instance.GetZPos(high.Coords[0]));
	Check("free: raised", high.Coords[0].Z > 0);
	map->At(7, 7).Level = 0;
}

void TestBlocked()
{
	Bounds(0, 0, 16, 16);
	FakeUnit blocker;
	Stand(blocker, 5, 5);
	Tank tank;
	tank.Anywhere = true;
	Randomizer copy = Random();
	int const direction = copy.RandomRanged(0, 7);
	Check("blocked: placed", ScenarioClass::PlaceNear(&tank, CellStruct{5, 5}, 1));
	Check("blocked: the cell not tried; the first of the ring",
		tank.Tried.size() == 1 && Is(tank.Tried[0], 5 + OffsetX[direction], 5 + OffsetY[direction]));

	// Infantry on infantry is let through; infantry on a unit or a unit on
	// infantry not.
	FakeInfantry soldier;
	Stand(soldier, 5, 5);
	Rifle rifle;
	rifle.Anywhere = true;
	ScenarioClass::PlaceNear(&rifle, CellStruct{5, 5}, 1);
	Check("blocked: infantry with infantry, on the cell", rifle.Tried.size() == 1 && Is(rifle.Tried[0], 5, 5));
	Tank other;
	other.Anywhere = true;
	ScenarioClass::PlaceNear(&other, CellStruct{5, 5}, 1);
	Check("blocked: a unit on infantry, beside it", other.Tried.size() == 1 && !Is(other.Tried[0], 5, 5));
	Stand(blocker, 5, 5);
	Rifle second;
	second.Anywhere = true;
	ScenarioClass::PlaceNear(&second, CellStruct{5, 5}, 1);
	Check("blocked: infantry on a unit, beside it", second.Tried.size() == 1 && !Is(second.Tried[0], 5, 5));

	// A blocked ring cell is skipped without an Unlimbo.
	FakeUnit ring;
	Tank third;
	third.Anywhere = true;
	copy = Random();
	int const next = copy.RandomRanged(0, 7);
	Stand(ring, 5 + OffsetX[next], 5 + OffsetY[next]);
	ScenarioClass::PlaceNear(&third, CellStruct{5, 5}, 1);
	int const after = (next + 1) % 8;
	Check("blocked: the ring's blocked cell skipped",
		third.Tried.size() == 1 && Is(third.Tried[0], 5 + OffsetX[after], 5 + OffsetY[after]));
	Clear(5 + OffsetX[next], 5 + OffsetY[next]);
	Clear(5, 5);
}

void TestRingOrder()
{
	Bounds(0, 0, 16, 16);
	FakeUnit blocker;
	Stand(blocker, 8, 8);
	Tank tank;
	Randomizer copy = Random();
	int const direction = copy.RandomRanged(0, 7);
	// Only the fourth of the ring takes it; distance 2 from the start.
	int const goal = (direction + 3) % 8;
	tank.Goal = CellStruct{static_cast<short>(8 + 2 * OffsetX[goal]), static_cast<short>(8 + 2 * OffsetY[goal])};
	Check("ring: placed", ScenarioClass::PlaceNear(&tank, CellStruct{8, 8}, 2));
	bool order = tank.Tried.size() == 4;
	for (int i = 0; order && i < 4; ++i) {
		int const d = (direction + i) % 8;
		order = Is(tank.Tried[static_cast<std::size_t>(i)], 8 + 2 * OffsetX[d], 8 + 2 * OffsetY[d]);
	}
	Check("ring: clockwise from the drawn direction, wrapping at 8", order);
	Clear(8, 8);
}

void TestJitter()
{
	Bounds(0, 0, 16, 16);
	FakeUnit blocker;
	Stand(blocker, 8, 8);
	Tank tank;
	Randomizer copy = Random();
	int const direction = copy.RandomRanged(0, 7);
	// The first round of eight fails; the second's first cell is moved by
	// the draws x step, x side, y step, y side.
	int const stepX = copy.RandomRanged(0, 1);
	int const sideX = copy.RandomRanged(0, 99);
	int const stepY = copy.RandomRanged(0, 1);
	int const sideY = copy.RandomRanged(0, 99);
	int const x = 8 + 3 * OffsetX[direction] + (sideX < 50 ? stepX : -stepX);
	int const y = 8 + 3 * OffsetY[direction] + (sideY < 50 ? stepY : -stepY);
	tank.Goal = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	// (Not one of the first round's cells unless the jitter is zero; then
	// the first round ends there.)
	bool const still = stepX == 0 && stepY == 0;
	Check("jitter: placed", ScenarioClass::PlaceNear(&tank, CellStruct{8, 8}, 3));
	if (still) {
		Check("jitter: no move, the first round's first cell", tank.Tried.size() == 1);
	} else {
		Check("jitter: eight plain, then the moved one", tank.Tried.size() == 9 && Is(tank.Tried[8], x, y));
	}
	Clear(8, 8);
}

void TestEdges()
{
	// Bounds 2..7 each way (left 2, top 2, width 6, height 6). From (7, 4)
	// eastward is clamped back onto (7, ...).
	Bounds(2, 2, 6, 6);
	FakeUnit blocker;
	Stand(blocker, 7, 4);
	// Draw until the direction is east (2); each try that is not east
	// places the tank on its first cell, which is checked to be clamped.
	bool clamped = true;
	bool sawEast = false;
	for (int attempt = 0; attempt < 40 && !sawEast; ++attempt) {
		// (A unit's constructor draws from Scenario's randomizer: the copy
		// is taken after it.)
		Tank one;
		one.Anywhere = true;
		Randomizer copy = Random();
		int const direction = copy.RandomRanged(0, 7);
		ScenarioClass::PlaceNear(&one, CellStruct{7, 4}, 1);
		int ex = 7 + OffsetX[direction];
		int ey = 4 + OffsetY[direction];
		if (ex > 7) {
			ex = 7;
		}
		if (ey > 7) {
			ey = 7;
		}
		if (ex == 7 && ey == 4) {
			// East clamps onto the cell itself: skipped, the next tried.
			sawEast = true;
			int const after = (direction + 1) % 8;
			int nx = 7 + OffsetX[after];
			int const ny = 4 + OffsetY[after];
			if (nx > 7) {
				nx = 7;
			}
			Check("edges: the clamped cell itself is skipped", one.Tried.size() == 1 && Is(one.Tried[0], nx, ny));
		} else if (one.Tried.size() != 1 || !Is(one.Tried[0], ex, ey)) {
			clamped = false;
		}
	}
	Check("edges: clamped into the bounds", clamped);
	Check("edges: east drawn", sawEast);

	// At the top-left: (2, 2) north-west at distance 5 is (2, 2) itself,
	// north (2, 2) too.
	Clear(7, 4);
	Stand(blocker, 2, 2);
	Tank corner;
	corner.Anywhere = true;
	Randomizer copy = Random();
	int const direction = copy.RandomRanged(0, 7);
	ScenarioClass::PlaceNear(&corner, CellStruct{2, 2}, 5);
	int d = direction;
	int ex = 0;
	int ey = 0;
	for (;;) {
		ex = 2 + 5 * OffsetX[d];
		ey = 2 + 5 * OffsetY[d];
		ex = ex > 7 ? 7 : (ex < 2 ? 2 : ex);
		ey = ey > 7 ? 7 : (ey < 2 ? 2 : ey);
		if (ex != 2 || ey != 2) {
			break;
		}
		d = (d + 1) % 8;
	}
	Check("edges: the corner's first cell off itself", corner.Tried.size() == 1 && Is(corner.Tried[0], ex, ey));
	Clear(2, 2);
}

void TestGiveUp()
{
	Bounds(0, 0, 16, 16);
	// From 32 on, no ring: the cell only.
	FakeUnit blocker;
	Stand(blocker, 6, 6);
	Tank tank;
	Randomizer const before = Random();
	Check("give up: distance 32", !ScenarioClass::PlaceNear(&tank, CellStruct{6, 6}, 32));
	Check("give up: nothing tried", tank.Tried.empty());
	Randomizer copy = before;
	Check("give up: no draw", copy.Random() == Random().Random());

	// From 31: one ring of two rounds, drawing 1 + 8 x 4 values.
	Tank last;
	Randomizer expected = Random();
	expected.RandomRanged(0, 7);
	for (int i = 0; i < 8; ++i) {
		expected.RandomRanged(0, 1);
		expected.RandomRanged(0, 99);
		expected.RandomRanged(0, 1);
		expected.RandomRanged(0, 99);
	}
	Check("give up: from 31, false", !ScenarioClass::PlaceNear(&last, CellStruct{6, 6}, 31));
	// Every cell 31 away is clamped to the map's edge (0 or 15): none is
	// the start, so each is tried, sixteen in all, except where the cell
	// is (0, 0), outside the usable area: north-west always in the first
	// round, in the second unless the jitter moves it.
	Check("give up: the ring tried", last.Tried.size() >= 14 && last.Tried.size() <= 15);
	bool edge = true;
	for (CellStruct const & cell : last.Tried) {
		edge = edge && (cell.X <= 1 || cell.X >= 14 || cell.Y <= 1 || cell.Y >= 14) && !Is(cell, 0, 0);
	}
	Check("give up: on the edges", edge);
	bool same = true;
	for (int i = 0; i < 4; ++i) {
		same = same && expected.Random() == Random().Random();
	}
	Check("give up: the draws, in order", same);
	Clear(6, 6);
}

} // namespace

// Library Delta 4 (Phobos 0.4): a naval vehicle is not put on a cell its
// SpeedType cannot move on (the world's clear ground costs nothing to
// Float, 5); a water cell takes it, a land vehicle is as before; Delta 3
// puts the ship on the free cell.
void TestShips()
{
	Bounds(0, 0, 16, 16);
	static UnitTypeClass boat;
	boat.Naval = true;
	boat.SpeedType = 5;
	float & water = GroundType::Array[static_cast<int>(LandType::Water)].Cost[5];
	float const savedWater = water;
	water = 1.0f;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Tank old;
	old.Type = &boat;
	old.Anywhere = true;
	Check("delta3: the ship on the land", ScenarioClass::PlaceNear(&old, CellStruct{5, 6}, 0) && old.Tried.size() == 1
		&& Is(old.Tried[0], 5, 6));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	map->At(5, 6).Land = LandType::Water;
	Tank ship;
	ship.Type = &boat;
	ship.Anywhere = true;
	Check("delta4: the ship on water", ScenarioClass::PlaceNear(&ship, CellStruct{5, 6}, 0) && ship.Tried.size() == 1
		&& Is(ship.Tried[0], 5, 6));
	map->At(5, 6).Land = LandType::Clear;
	Tank landed;
	landed.Type = &boat;
	landed.Anywhere = true;
	Check("delta4: no water, nowhere", !ScenarioClass::PlaceNear(&landed, CellStruct{5, 6}, 30) && landed.Tried.empty());
	static UnitTypeClass truck;
	truck.SpeedType = 5;
	Tank car;
	car.Type = &truck;
	car.Anywhere = true;
	Check("delta4: not naval, as before", ScenarioClass::PlaceNear(&car, CellStruct{5, 6}, 0) && car.Tried.size() == 1);
	Library::Clear();
	water = savedWater;
	old.Type = nullptr;
	ship.Type = nullptr;
	landed.Type = nullptr;
	car.Type = nullptr;
}

int main()
{
	static World world;
	map = &world;
	TestFreeCell();
	TestBlocked();
	TestRingOrder();
	TestJitter();
	TestEdges();
	TestGiveUp();
	TestShips();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
