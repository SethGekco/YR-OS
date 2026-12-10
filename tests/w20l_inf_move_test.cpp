// InfantryClass::MoveTo (slot 319, wave 20b, lower range), run by its
// qualified name on the wave 10a world (flat, empty cells). Expected values
// from a small Python model of the disassembly of 0x51DBD0 (kept in the
// comments): Direction_Between from the soldier to the spot, the raw
// facing plus 0x7FFF as a short, less 0x3FFF, times -2 pi / 65536; X plus
// cos x 124, Y less sin x 124, both cut; then CellClass's sub-position
// search, whose corner is the cell of that near point (not of the cell
// asked about) and whose spot is the near point's quarter.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"

#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

struct Legs : FakeLocomotion
{
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		Moved = to;
	}
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	int Moves = 0;
	CoordStruct Moved{};
	bool Moving = true;
};

struct Walker : FakeInfantry
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		AskedCell = destination;
		AskedFacing = static_cast<int>(facing);
		AskedLevel = level;
		AskedSource = source;
		AskedAlt = alt;
		return Occupied;
	}
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Marks;
		Marked = coords;
	}
	void UnmarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Unmarks;
		Unmarked = coords;
	}
	int Occupied = 0;
	mutable int Asked = 0;
	mutable CellClass * AskedCell = nullptr;
	mutable int AskedFacing = 0;
	mutable int AskedLevel = 0;
	mutable CellClass * AskedSource = reinterpret_cast<CellClass *>(1);
	mutable bool AskedAlt = false;
	int Marks = 0;
	int Unmarks = 0;
	CoordStruct Marked{-1, -1, -1};
	CoordStruct Unmarked{-1, -1, -1};
};

bool Is(CoordStruct const & c, int x, int y, int z)
{
	if (c.X == x && c.Y == y && c.Z == z) {
		return true;
	}
	std::printf("  got {%d, %d, %d}, expected {%d, %d, %d}\n", c.X, c.Y, c.Z, x, y, z);
	return false;
}

// A live soldier at the centre of cell (5, 5), (1408, 1408).
Walker * Fresh(Legs * legs)
{
	world->Reset();
	Walker * const walker = new Walker; // never deleted
	walker->Type = new InfantryTypeClass; // never deleted
	Place(*walker, Centre(5, 5));
	walker->Locomotor = legs;
	return walker;
}

void TestFirstSearch()
{
	Legs * const legs = new Legs; // never deleted
	// (1808, 1608) in cell (7, 6): the near point (1697.08, 1552.57) lies
	// in cell (6, 6), north-east quarter (spot 2): (1536 + 192, 1536 + 64).
	{
		Walker * const walker = Fresh(legs);
		CoordStruct coords{1808, 1608, 0};
		bool const moved = walker->InfantryClass::MoveTo(&coords);
		// VERIFIES 0x51DBD0
		Check("east-south-east: written back, the near point's cell's north-east spot", Is(coords, 1728, 1600, 0));
		// VERIFIES 0x51DBD0
		Check("moving: true, the locomotor told, the bits moved from Location",
			moved && legs->Moves == 1 && Is(legs->Moved, 1728, 1600, 0) && walker->Unmarks == 1
				&& Is(walker->Unmarked, 1408, 1408, 0) && walker->Marks == 1 && Is(walker->Marked, 1728, 1600, 0)
				&& walker->Asked == 0);
	}
	// (1108, 1708): near (1195.66, 1620.30), cell (4, 6), spot 2.
	{
		Walker * const walker = Fresh(legs);
		CoordStruct coords{1108, 1708, 0};
		// VERIFIES 0x51DBD0
		Check("south-west: cell (4, 6)'s north-east spot", walker->InfantryClass::MoveTo(&coords) && Is(coords, 1216, 1600, 0));
	}
	// (1708, 1108): near (1620.34, 1195.70), cell (6, 4), spot 3.
	{
		Walker * const walker = Fresh(legs);
		CoordStruct coords{1708, 1108, 0};
		// VERIFIES 0x51DBD0
		Check("north-east: cell (6, 4)'s south-west spot", walker->InfantryClass::MoveTo(&coords) && Is(coords, 1600, 1216, 0));
	}
	// Not moving afterwards, or not alive: false, the position written, no
	// bits moved.
	{
		Walker * const walker = Fresh(legs);
		legs->Moving = false;
		CoordStruct coords{1808, 1608, 0};
		// VERIFIES 0x51DBD0
		Check("not moving: false, written back, no bits", !walker->InfantryClass::MoveTo(&coords) && Is(coords, 1728, 1600, 0)
			&& walker->Marks == 0 && walker->Unmarks == 0);
		legs->Moving = true;
		walker->IsAlive = false;
		int const moves = legs->Moves;
		coords = CoordStruct{1808, 1608, 0};
		// VERIFIES 0x51DBD0
		Check("dead: false after the locomotor was told", !walker->InfantryClass::MoveTo(&coords) && legs->Moves == moves + 1
			&& walker->Marks == 0);
	}
}

void TestSecondSearch()
{
	Legs * const legs = new Legs; // never deleted
	// A vehicle in cell (7, 6): no room near (1808, 1608). The cell may be
	// entered: the search again, 128 out, toward the zero position (the
	// direction from (1408, 1408) to (0, 0)): near (1898.50, 1698.52), cell
	// (7, 6), the centre (contents ignored, no draw): (1920, 1664).
	{
		Walker * const walker = Fresh(legs);
		world->At(7, 6).OccupationFlags = 0x20;
		CoordStruct coords{1808, 1608, 0};
		Randomizer const before = ScenarioClass::Instance->Random;
		bool const moved = walker->InfantryClass::MoveTo(&coords);
		// VERIFIES 0x51DBD0
		Check("no room: slot 107 asked of the cell asked about (no facing, any level, no source, alt)",
			walker->Asked == 1 && walker->AskedCell == &world->At(7, 6) && walker->AskedFacing == -1 && walker->AskedLevel == -1
				&& walker->AskedSource == nullptr && walker->AskedAlt);
		// VERIFIES 0x51DBD0
		Check("no room: 128 out toward the zero position, any spot", moved && Is(coords, 1920, 1664, 0)
			&& std::memcmp(&before, &ScenarioClass::Instance->Random, sizeof before) == 0);
	}
	// (1708, 1108) with cell (6, 4) taken: near (1798.50, 1198.52), cell
	// (7, 4), spot 3: (1792 + 64, 1024 + 192).
	{
		Walker * const walker = Fresh(legs);
		world->At(6, 4).OccupationFlags = 0x20;
		CoordStruct coords{1708, 1108, 0};
		// VERIFIES 0x51DBD0
		Check("no room north-east: cell (7, 4)'s south-west spot",
			walker->InfantryClass::MoveTo(&coords) && Is(coords, 1856, 1216, 0));
	}
	// The cell may not be entered: the zero position stays, false.
	{
		Walker * const walker = Fresh(legs);
		world->At(7, 6).OccupationFlags = 0x20;
		walker->Occupied = 1;
		int const moves = legs->Moves;
		CoordStruct coords{1808, 1608, 0};
		// VERIFIES 0x51DBD0
		Check("no room, no entry: false, the zero position written back, the locomotor not told",
			!walker->InfantryClass::MoveTo(&coords) && Is(coords, 0, 0, 0) && legs->Moves == moves && walker->Marks == 0);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	TestFirstSearch();
	TestSecondSearch();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
