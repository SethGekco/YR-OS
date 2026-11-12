// VERIFIES 0x7447B0 (UnitClass::AssignDestination_7447B0)
//
// Wave 13a, foundation: the stops a digging unit plans toward a target.
// Expected values by hand from the disassembly, on the wave 10a world with
// tracked units allowed on clear ground and, where a case needs one, the
// low bridge of w11m_map_test (heads (6, 7) to (8, 7) along X, ends (5, 7)
// and (9, 7)) or a wall of rim cells across row 7 (two zones, so that
// AStarAttempt answers yes). A cell near a position is the position itself
// when it qualifies; the two cases where it does not (the first ring, the
// candidate picked by the frame number, 100 % 8 = 4: the fifth in ring
// order) are checked first against NearByLocation itself (separately
// verified) as preconditions. Not covered: the stops near both bridge ends
// and the any-zone and last-resort searches past them.
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "ground/groundtype.h"
#include "unit/unitclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

MapClass & Map() { return MapClass::Instance; }

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// A unit whose destination (slot 19) and bridge state (slot 47) are
// scripted; its height is the fakes' Height.
struct Digger : FakeUnit
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		(void)docker;
		*result = Heading;
		return result;
	}
	bool IsOnBridge(TechnoClass * docker) const override
	{
		(void)docker;
		return OnBridge;
	}
	CoordStruct Heading{};
	bool OnBridge = false;
};

void Rezone()
{
	Map().Update_Pathfinding_1();
	for (int level = 0; level < 3; ++level) {
		Map().RebuildSubzones(level);
	}
}

void Wall()
{
	for (int x = 0; x < World::Side; ++x) {
		world->Entry(x, 7).CellPassability = 7;
	}
	Rezone();
}

// The bridge of w11m_map_test on rows 7 to `row`.
struct Bridge
{
	explicit Bridge(int row = 7)
	{
		SavedSet = IsometricTileTypeClass::BridgeSet;
		IsometricTileTypeClass::BridgeSet = 100;
		for (int r = 7; r <= row; ++r) {
			for (int x = 6; x <= 8; ++x) {
				world->At(x, r).Flags = static_cast<unsigned>(CellFlag::BridgeHead) | 0x800u;
			}
			world->At(5, r).IsoTileTypeIndex = 100;
			world->At(9, r).IsoTileTypeIndex = 105;
		}
	}
	~Bridge() { IsometricTileTypeClass::BridgeSet = SavedSet; }
	int SavedSet;
};

// Not a place to dig: a bridge body cell (flag 0x400), no bridge head.
void NoDigging(int x, int y)
{
	world->At(x, y).Flags |= static_cast<unsigned>(CellFlag::BridgeBody);
}

bool IsCell(AbstractClass * object, int x, int y)
{
	return object == &world->At(x, y);
}

CellStruct Near(CellStruct const & at, bool sameLevel, bool burrowable)
{
	CellStruct const anywhere{0, 0};
	CellStruct result{99, 99};
	Map().NearByLocation(result, at, 1, Map().GetMovementZoneType(at, MovementZone::Normal, false), MovementZone::Normal,
		false, 1, 1, false, sameLevel, burrowable, true, anywhere, false, false);
	return result;
}

struct Fixture
{
	Fixture()
	{
		unit = new Digger;
		target = new FakeObject(AbstractType::Unit);
		filler = new FakeObject(AbstractType::Unit);
	}
	// A plan for a unit heading for (hx, hy) toward a target at (tx, ty);
	// the plan starts with a stale entry, which the call clears.
	AbstractClass * Plan(int hx, int hy, int tx, int ty)
	{
		unit->Heading = Centre(hx, hy);
		unit->Location = Centre(1, 1); // where it stands is not asked
		target->Location = Centre(tx, ty);
		unit->unknown_abstract_array_588.Clear();
		unit->unknown_abstract_array_588.AddItem(filler);
		return unit->AssignDestination_7447B0(target);
	}
	int Left() const { return unit->unknown_abstract_array_588.Count; }
	AbstractClass * Next(int i) const { return unit->unknown_abstract_array_588.Items[i]; }
	Digger * unit;
	FakeObject * target;
	FakeObject * filler;
};

void TestBelowTheGround(Fixture & f)
{
	world->Reset();
	// Diggable ground under the unit and the target: straight there.
	Check("dig: diggable both ends, the target", f.Plan(5, 5, 6, 6) == f.target && f.Left() == 0);
	// The target's cell not diggable, the two neighbours: AStarAttempt says
	// no, straight there.
	NoDigging(6, 6);
	Check("dig: next door, the target", f.Plan(5, 5, 6, 6) == f.target && f.Left() == 0);
	world->Reset();

	// Across the wall onto a cell it cannot dig into: a diggable cell next
	// to it first (the fifth of the first ring), then the target.
	Wall();
	NoDigging(5, 9);
	CellStruct const there{5, 9};
	CellStruct const near = Near(there, true, true);
	Check("precondition: the first ring's fifth, (6, 8)", near.X == 6 && near.Y == 8);
	AbstractClass * const first = f.Plan(5, 5, 5, 9);
	Check("dig: across the wall, a cell near the target first", IsCell(first, 6, 8));
	Check("dig: across the wall, then the target", f.Left() == 1 && f.Next(0) == f.target);
	world->Reset();
}

void TestOnTheGround(Fixture & f)
{
	world->Reset();
	// The unit's cell not diggable, the target's diggable, across the
	// wall: a diggable cell near the unit first, then the target.
	Wall();
	NoDigging(5, 5);
	CellStruct const here{5, 5};
	CellStruct const near = Near(here, true, true);
	Check("precondition: the first ring's fifth, (6, 4)", near.X == 6 && near.Y == 4);
	AbstractClass * const first = f.Plan(5, 5, 5, 9);
	Check("ground: across the wall, a cell near the unit first", IsCell(first, 6, 4));
	Check("ground: then the target", f.Left() == 1 && f.Next(0) == f.target);
	world->Reset();

	// Next door: AStarAttempt says no, straight there.
	NoDigging(5, 5);
	Check("ground: next door, the target", f.Plan(5, 5, 6, 5) == f.target && f.Left() == 0);
	world->Reset();
}

void TestTowardABridge(Fixture & f)
{
	world->Reset();
	{
		Bridge bridge;
		// Toward a bridge head from beside its east end: no search worth
		// it, the end first (the nearer one from the target itself: as
		// near both ways, the east one), then the target.
		NoDigging(9, 8);
		AbstractClass * first = f.Plan(9, 8, 7, 7);
		Check("bridge: from the ground, the bridge end first", IsCell(first, 9, 7));
		Check("bridge: from the ground, then the target", f.Left() == 1 && f.Next(0) == f.target);
		// The same from diggable ground.
		world->At(9, 8).Flags = 0;
		first = f.Plan(9, 8, 7, 7);
		Check("bridge: from below, the bridge end first", IsCell(first, 9, 7) && f.Left() == 1 && f.Next(0) == f.target);
		// Already at the end: the target alone.
		Check("bridge: at the end already, the target", f.Plan(9, 7, 7, 7) == f.target && f.Left() == 0);
	}
	world->Reset();
}

void TestOnABridge(Fixture & f)
{
	world->Reset();
	{
		Bridge bridge;
		f.unit->OnBridge = true;
		// On the bridge toward diggable ground past its east end: that end
		// (the nearer to the target) first, then the target.
		AbstractClass * first = f.Plan(7, 7, 10, 7);
		Check("on bridge: the end toward the target first", IsCell(first, 9, 7));
		Check("on bridge: then the target", f.Left() == 1 && f.Next(0) == f.target);
		// Toward the west: the west end.
		first = f.Plan(7, 7, 4, 7);
		Check("on bridge: westward, the west end", IsCell(first, 5, 7) && f.Left() == 1 && f.Next(0) == f.target);
		// Toward ground it cannot dig into: the same.
		NoDigging(10, 7);
		first = f.Plan(7, 7, 10, 7);
		Check("on bridge: to undiggable ground, the end", IsCell(first, 9, 7) && f.Left() == 1 && f.Next(0) == f.target);
		f.unit->OnBridge = false;
	}
	world->Reset();
	{
		Bridge bridge(8);
		f.unit->OnBridge = true;
		// From one bridge to another lane of it: the unit's end, the
		// target's end, then the target.
		AbstractClass * const first = f.Plan(7, 7, 7, 8);
		Check("bridge to bridge: the unit's end first", IsCell(first, 9, 7));
		Check("bridge to bridge: the target's end, then the target", f.Left() == 2 && IsCell(f.Next(0), 9, 8)
			&& f.Next(1) == f.target);
		f.unit->OnBridge = false;
	}
	world->Reset();
}

void TestNothingFound(Fixture & f)
{
	world->Reset();
	// On a bridge (as the unit says) but in a pocket of one undiggable
	// cell, below the ground: no cell near it to dig, no zone shared with
	// the target, and below the ground the last resort answers null.
	for (int y = 4; y <= 6; ++y) {
		for (int x = 4; x <= 6; ++x) {
			if (x != 5 || y != 5) {
				world->Entry(x, y).CellPassability = 7;
			}
		}
	}
	Rezone();
	NoDigging(5, 5);
	f.unit->OnBridge = true;
	f.unit->Height = -10;
	CellStruct const here{5, 5};
	CellStruct const near = Near(here, true, true);
	Check("precondition: no diggable cell in the pocket's zone", near.X == 0 && near.Y == 0);
	Check("nothing: null", f.Plan(5, 5, 10, 10) == nullptr);
	Check("nothing: the plan left empty", f.Left() == 0);
	f.unit->OnBridge = false;
	f.unit->Height = 0;
	world->Reset();
}

} // namespace

int main()
{
	world = new World;
	// Tracked units (speed type 1) may cross clear ground.
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	Fixture * const f = new Fixture;
	TestBelowTheGround(*f);
	TestOnTheGround(*f);
	TestTowardABridge(*f);
	TestOnABridge(*f);
	TestNothingFound(*f);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
