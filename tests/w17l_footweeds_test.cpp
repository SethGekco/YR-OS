// VERIFIES 0x4DD9F0
// VERIFIES 0x4DD890
// VERIFIES 0x4DDB90
// FootClass's weeds search (wave 17b, lower range), run by their qualified
// names on the wave 10a ground with a vehicle whose cell question is
// scripted. Expected values by hand from the disassembly. The type's
// MovementZone is -1 throughout, which MapClass::AreCellsInSameZone (wave
// 12) answers true without the zone tables.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void Weeds(int x, int y, unsigned char data = 0x30)
{
	CellAt(x, y)->Land = LandType::Weeds;
	CellAt(x, y)->OverlayData = data;
}

void Run()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	UnitTypeClass type("W17LWEED");
	Vehicle unit;
	unit.Type = &type;
	unit.Owner = &house;
	LentLocomotor lent(unit); // the weed test asks its destination

	auto ready = [&]() {
		Place(unit, Centre(8, 8));
		type.MovementZone = -1;
		unit.OccupiedScripted = true;
		unit.Occupied = 0;
		unit.OccupiedAsked = 0;
		unit.IsOwnedByCurrentPlayer = false;
		unit.Destination = nullptr;
		unit.DestinationsSet = 0;
		unit.LastDestinationSet = nullptr;
		for (int i = 0; i < World::Side * World::Side; ++i) {
			CellClass * const cell = CellAt(i % World::Side, i / World::Side);
			cell->Land = LandType::Clear;
			cell->OverlayData = 0;
			cell->AltFlags = 0;
		}
	};

	// The cell test: the step is taken and kept.
	ready();
	Weeds(9, 8);
	CellStruct cell{8, 8};
	Check("weeds: taken", unit.FootClass::IsWeedCell(&cell, 1, 0) && Is(cell, 9, 8));
	Check("weeds: the cell asked about, facing none, no source, alt", unit.OccupiedAsked == 1
		&& unit.LastOccupiedCell == CellAt(9, 8) && unit.LastOccupiedFacing == -1
		&& unit.LastOccupiedSource == nullptr && unit.LastOccupiedAlt);
	Weeds(9, 8, 0x2F);
	cell = CellStruct{8, 8};
	Check("too little: refused, the step kept", !unit.FootClass::IsWeedCell(&cell, 1, 0) && Is(cell, 9, 8));
	cell = CellStruct{8, 8};
	Check("clear land: refused", !unit.FootClass::IsWeedCell(&cell, 0, 0));
	Weeds(9, 8);
	unit.Occupied = 1;
	cell = CellStruct{8, 8};
	Check("occupied: refused", !unit.FootClass::IsWeedCell(&cell, 1, 0));
	unit.Occupied = 0;
	// (0, 0) is outside this ground's usable area: the cell stays.
	Weeds(0, 0);
	cell = CellStruct{0, 1};
	unit.OccupiedAsked = 0;
	Check("outside: refused, the cell kept", !unit.FootClass::IsWeedCell(&cell, 0, -1) && Is(cell, 0, 1)
		&& unit.OccupiedAsked == 0);

	// Shroud counts only for the player's foot in a campaign.
	unit.IsOwnedByCurrentPlayer = true;
	cell = CellStruct{8, 8};
	Check("the player's, shrouded: refused", !unit.FootClass::IsWeedCell(&cell, 1, 0) && Is(cell, 9, 8));
	CellAt(9, 8)->AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	cell = CellStruct{8, 8};
	Check("the player's, mapped: taken", unit.FootClass::IsWeedCell(&cell, 1, 0));
	CellAt(9, 8)->AltFlags = 0;
	SessionClass::Instance.GameMode = 5;
	cell = CellStruct{8, 8};
	Check("skirmish: shroud not asked", unit.FootClass::IsWeedCell(&cell, 1, 0));
	SessionClass::Instance.GameMode = 0;
	unit.IsOwnedByCurrentPlayer = false;
	cell = CellStruct{8, 8};
	Check("not the player's: shroud not asked", unit.FootClass::IsWeedCell(&cell, 1, 0));

	// The ring search.
	CellStruct found{};
	ready();
	Weeds(8, 8);
	Weeds(9, 8);
	unit.FootClass::SearchForWeeds(&found, 3);
	Check("search: the own cell first", Is(found, 8, 8) && unit.OccupiedAsked == 1);
	ready();
	Weeds(7, 7);
	Weeds(8, 7);
	unit.FootClass::SearchForWeeds(&found, 3);
	Check("search: the last of the ring, not the first", Is(found, 8, 7));
	ready();
	Weeds(8, 7);
	Weeds(9, 9);
	unit.FootClass::SearchForWeeds(&found, 3);
	Check("search: the corner found last", Is(found, 9, 9));
	ready();
	Weeds(7, 8);
	Weeds(10, 10);
	unit.FootClass::SearchForWeeds(&found, 3);
	Check("search: ring 1 ends it", Is(found, 7, 8));
	ready();
	Weeds(10, 8);
	unit.FootClass::SearchForWeeds(&found, 3);
	Check("search: ring 2", Is(found, 10, 8));
	ready();
	Weeds(10, 8);
	unit.FootClass::SearchForWeeds(&found, 2);
	Check("search: rings below the radius only", Is(found, 0, 0) && unit.OccupiedAsked == 1 + 12);
	ready();
	Weeds(9, 8);
	unit.FootClass::SearchForWeeds(&found, 1);
	Check("search: radius 1, the own cell only", Is(found, 0, 0) && unit.OccupiedAsked == 1);

	// The move.
	ready();
	Weeds(10, 8);
	Check("move: to the cell found", !unit.FootClass::MoveToWeed(3) && unit.DestinationsSet == 1
		&& unit.LastDestinationSet == CellAt(10, 8));
	ready();
	Weeds(8, 8);
	Check("move: already there", unit.FootClass::MoveToWeed(3) && unit.DestinationsSet == 0);
	ready();
	Check("move: nothing found", !unit.FootClass::MoveToWeed(3) && unit.DestinationsSet == 0);
	ready();
	Weeds(8, 8);
	unit.Destination = CellAt(3, 3);
	Check("move: a destination already, nothing asked", !unit.FootClass::MoveToWeed(3)
		&& unit.OccupiedAsked == 0 && unit.DestinationsSet == 0);
	unit.Destination = nullptr;

	ready();
	unit.InLimbo = true;
	unit.IsOnMap = false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Run();
	SessionClass::Instance.GameMode = savedMode;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
