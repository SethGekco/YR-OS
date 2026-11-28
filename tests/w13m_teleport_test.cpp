// VERIFIES 0x718B70
// The chrono locomotor's search for where a warp ends (Find_Destination,
// wave 13b, middle range), on the wave 10a ground. Expected values by hand
// from the disassembly; where the answer is a converted callee's (the
// nearest free cell, NearByLocation; an infantry sub-position,
// CellClass::FindInfantrySubposition; the ground's height, GetZPos, all
// separately verified) the test asks that callee the same question.
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/teleportlocomotionclass.h"

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

// A vehicle whose occupation marks are recorded (the unmarks are the
// fakes').
struct Warper : Vehicle
{
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarksSet;
		LastMarked = coords;
	}
	int MarksSet = 0;
	CoordStruct LastMarked{};
};

// An infantry whose cell question (slot 107) and marks are scripted and
// recorded.
struct Soldier : FakeInfantry
{
	int IsCellOccupied(CellClass * destination, FacingType, int, CellClass *, bool) const override
	{
		++OccupiedAsked;
		LastOccupiedCell = destination;
		return Occupied;
	}
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarksSet;
		LastMarked = coords;
	}
	int Occupied = 0;
	mutable int OccupiedAsked = 0;
	mutable CellClass * LastOccupiedCell = nullptr;
	int MarksSet = 0;
	CoordStruct LastMarked{};
};

void TestVehicle()
{
	world->Reset();
	UnitTypeClass type;
	type.SpeedType = 2; // wheels: the test ground's passable speed
	type.MovementZone = static_cast<int>(MovementZone::Normal);
	Warper tank;
	tank.Type = &type;
	Place(tank, Centre(5, 5));
	TeleportLocomotionClass loco;
	loco.Owner = &tank;
	loco.LinkedTo = &tank;
	tank.OccupiedScripted = true;

	// No spot: the zero coordinate. The mark lifted and put back where it
	// stands; false.
	Check("zero: false", !loco.Find_Destination(Zero));
	Check("zero: unmarked and marked where it stands", tank.Unmarks == 1 && Same(tank.LastUnmarked, tank.Location)
		&& tank.MarksSet == 1 && Same(tank.LastMarked, tank.Location) && Same(loco.LastCoords, Zero));
	Check("zero: no cell asked", tank.OccupiedAsked == 0);

	// A cell it may stand on: its centre on the ground there (an off-centre
	// spot, a raised cell). Unmarked twice (where it stood, then at the
	// still empty LastCoords), marked twice there.
	world->At(8, 8).Level = 2;
	CoordStruct const ground = Centre(8, 8, MapClass::Instance.GetZPos(Centre(8, 8)));
	Check("free: true", loco.Find_Destination(CoordStruct{8 * 256 + 10, 8 * 256 + 250, 55}));
	Check("free: the centre on the ground", Same(loco.LastCoords, ground) && ground.Z > 0);
	Check("free: the cell asked (bridge bits)", tank.OccupiedAsked == 1 && tank.LastOccupiedCell == &world->At(8, 8)
		&& tank.LastOccupiedFacing == -1 && tank.LastOccupiedSource == nullptr && tank.LastOccupiedAlt);
	Check("free: unmarked where it stood and at the empty spot", tank.Unmarks == 3 && Same(tank.LastUnmarked, Zero));
	Check("free: marked there twice", tank.MarksSet == 3 && Same(tank.LastMarked, ground));

	// The cell of the zero cell (0, 0): no cell; LastCoords stays and is
	// marked again, true (quirk kept).
	Check("cell (0, 0): true", loco.Find_Destination(Centre(0, 0)));
	Check("cell (0, 0): LastCoords kept and marked again", Same(loco.LastCoords, ground) && tank.Unmarks == 4
		&& Same(tank.LastUnmarked, ground) && tank.MarksSet == 4 && Same(tank.LastMarked, ground)
		&& tank.OccupiedAsked == 1);

	// A cell it may not stand on (water, which wheels do not cross): the
	// nearest free one (NearByLocation from that cell, its zone, wheels,
	// not the same level only).
	tank.Occupied = 1;
	CellStruct const blocked{9, 6};
	world->At(9, 6).Land = LandType::Water;
	int const zone = MapClass::Instance.GetMovementZoneType(blocked, MovementZone::Normal, false);
	CellStruct near;
	MapClass::Instance.NearByLocation(near, blocked, 2, zone, MovementZone::Normal, false, 1, 1, false, false, false, true,
		CellStruct{0, 0}, false, false);
	Check("taken: some other cell near", (near.X != 9 || near.Y != 6) && near.X >= 8 && near.X <= 10 && near.Y >= 5
		&& near.Y <= 7);
	CoordStruct const nearCentre = Centre(near.X, near.Y, MapClass::Instance.GetZPos(Centre(near.X, near.Y)));
	Check("taken: true", loco.Find_Destination(Centre(9, 6)));
	Check("taken: the nearest free cell's centre", Same(loco.LastCoords, nearCentre));
	tank.Occupied = 0;

	// Immobilized: marked again where it was marked, nothing searched.
	tank.IsImmobilized = true;
	int const asked = tank.OccupiedAsked;
	int const marks = tank.MarksSet;
	Check("immobilized: true", loco.Find_Destination(Centre(10, 10)));
	Check("immobilized: kept, marked twice", Same(loco.LastCoords, nearCentre) && tank.MarksSet == marks + 2
		&& tank.OccupiedAsked == asked);
	tank.IsImmobilized = false;
	tank.Type = nullptr;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

void TestInfantry()
{
	world->Reset();
	InfantryTypeClass type;
	type.SpeedType = 2;
	type.MovementZone = static_cast<int>(MovementZone::Normal);
	Soldier soldier;
	soldier.Type = &type;
	Place(soldier, Centre(5, 5));
	LentLocomotor lent(soldier); // asked for its destination: the stand-in
	TeleportLocomotionClass loco;
	loco.Owner = &soldier;
	loco.LinkedTo = &soldier;
	soldier.CurrentMission = Mission::Guard;
	soldier.QueuedMission = Mission::None;

	// A free cell: the sub-position the cell gives for the spot (the
	// south-east quarter of cell (7, 7), sub-position 4); the mark once
	// there.
	CoordStruct const spot{7 * 256 + 230, 7 * 256 + 230, 0};
	CoordStruct expected;
	world->At(7, 7).FindInfantrySubposition(&expected, spot, false, false, false);
	Check("infantry free: the south-east sub-position", expected.X == 7 * 256 + 192 && expected.Y == 7 * 256 + 192);
	Check("infantry free: true", loco.Find_Destination(spot));
	Check("infantry free: that sub-position", Same(loco.LastCoords, expected));
	Check("infantry free: its cell asked, marked once", soldier.OccupiedAsked == 1
		&& soldier.LastOccupiedCell == &world->At(7, 7) && soldier.MarksSet == 1 && Same(soldier.LastMarked, expected));
	// Refused by the cell question: none (no destination); marked where it
	// stands, false.
	soldier.Occupied = 1;
	Check("infantry refused: false", !loco.Find_Destination(spot));
	Check("infantry refused: nothing, marked where it stands", Same(loco.LastCoords, Zero)
		&& Same(soldier.LastMarked, soldier.Location));
	soldier.Occupied = 0;

	// A vehicle on the cell: no room for infantry ...
	Vehicle tank;
	Place(tank, Centre(7, 7));
	LentLocomotor lentTank(tank); // asked for its destination (the one entered): the stand-in
	world->At(7, 7).OccupationFlags |= 0x20u;
	Check("vehicle there: false", !loco.Find_Destination(spot) && Same(loco.LastCoords, Zero));
	// ... unless that vehicle is what it is entering: Enter queued becomes
	// the mission first (slots 128 and 123).
	soldier.Destination = &tank;
	soldier.QueuedMission = Mission::Enter;
	Check("entering the vehicle: true", loco.Find_Destination(spot));
	Check("entering: the queued mission current", soldier.CurrentMission == Mission::Enter
		&& soldier.QueuedMission == Mission::None);
	CoordStruct entered;
	world->At(7, 7).FindInfantrySubposition(&entered, spot, true, false, false);
	Check("entering: the sub-position despite the vehicle", Same(loco.LastCoords, entered)
		&& entered.X == 7 * 256 + 192 && entered.Y == 7 * 256 + 192);

	// Not entering (guarding) with the vehicle as its destination: no room
	// there, so the nearest free cell around the vehicle (NearByLocation,
	// the same level only), the sub-position at its centre (the random
	// order disabled: the north-east quarter, 2, first).
	soldier.CurrentMission = Mission::Guard;
	int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, MovementZone::Normal, false);
	CellStruct near;
	MapClass::Instance.NearByLocation(near, CellStruct{7, 7}, 2, zone, MovementZone::Normal, false, 1, 1, false, true,
		false, true, CellStruct{0, 0}, false, false);
	Check("around the vehicle: a cell beside it", (near.X != 7 || near.Y != 7) && near.X >= 6 && near.X <= 8
		&& near.Y >= 6 && near.Y <= 8);
	Randomizer & random = ScenarioClass::Instance->Random;
	random.Disabled = true;
	CoordStruct around;
	CoordStruct centre;
	MapClass::Instance.GetCellAt(near)->GetCoords(&centre);
	MapClass::Instance.GetCellAt(near)->FindInfantrySubposition(&around, centre, false, false, false);
	Check("around the vehicle: true", loco.Find_Destination(spot));
	random.Disabled = false;
	Check("around the vehicle: the sub-position there", Same(loco.LastCoords, around)
		&& around.X == near.X * 256 + 192 && around.Y == near.Y * 256 + 64);

	world->At(7, 7).OccupationFlags &= ~0x20u;
	soldier.Destination = nullptr;
	soldier.Type = nullptr;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestVehicle();
	TestInfantry();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
