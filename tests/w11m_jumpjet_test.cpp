// A jumpjet's stop and its take-off from the ground (wave 11b, middle
// range).
// VERIFIES 0x54B4D0 (JumpjetLocomotionClass::Stop_Moving, slot 18)
// VERIFIES 0x54B980 (JumpjetLocomotionClass::Process_Grounded)
// VERIFIES 0x54AD00 (JumpjetLocomotionClass::~JumpjetLocomotionClass)
//
// Expected values by hand from the disassembly, except the free cell and
// the floor height: those come from MapClass::NearByLocation and GetZPos
// (separately verified) asked with the arguments the disassembly passes,
// and the hand checks pin the cell for the simple boards used here. The
// jumpjet is fakes.h's FakeJumpjet (Move_To records); the converted bodies
// are called by their qualified names.
#include "w10a_world.h"

#include "aircraft/aircrafttrackerclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

bool Same(CellStruct const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

WarheadTypeClass * const C4 = reinterpret_cast<WarheadTypeClass *>(static_cast<std::uintptr_t>(0xC4C4));

struct Rig
{
	Rig()
	{
		type.SpeedType = 2; // walks the world's clear ground
		type.MovementZone = 0;
		house.Type = &country;
		unit.Type = &type;
		unit.Owner = &house;
		unit.Health = 200;
		unit.Location = CoordStruct{7 * 256 + 100, 7 * 256 + 20, 0};
		jump.Owner = &unit;
		jump.LinkedTo = &unit;
		jump.IsMoving = true;
		jump.Height = 500;
	}
	UnitTypeClass type;
	HouseTypeClass country;
	HouseClass house;
	FakeUnit unit;
	FakeJumpjet jump;
};

void ClearBoard()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
	Unsorted::CurrentFrame = 100;
}

// --- 0x54B4D0 ---------------------------------------------------------------

void TestStop()
{
	ClearBoard();
	RulesClass::Instance->C4Warhead = C4;
	int const savedBridge = InitialValues::g_abc5dc;
	InitialValues::g_abc5dc = 416;
	auto rig = std::make_unique<Rig>();
	FakeJumpjet & jump = rig->jump;
	FakeUnit & unit = rig->unit;

	// Not moving, or a scenario being set up: nothing.
	jump.IsMoving = false;
	jump.JumpjetLocomotionClass::Stop_Moving();
	Unsorted::ScenarioInit = 1;
	jump.IsMoving = true;
	jump.JumpjetLocomotionClass::Stop_Moving();
	Unsorted::ScenarioInit = 0;
	Check("stop: idle or setting up, nothing", jump.Moves == 0 && unit.Unmarks == 0 && unit.DamagesReceived == 0);

	// (1892, 1812) is cell (7, 7), free: its centre at the floor height.
	jump.JumpjetLocomotionClass::Stop_Moving();
	CoordStruct centre{7 * 256 + 128, 7 * 256 + 128, 0};
	int const floor = MapClass::Instance.GetZPos(centre);
	Check("stop: to the free cell's centre", jump.Moves == 1 && Same(jump.MovedTo, 1920, 1920, floor));
	Check("stop: no destination, nothing given up", unit.Unmarks == 0);

	// A blocked cell: the free cell NearByLocation finds for the type
	// (frame 100 picks (8, 6) of the first ring); at level 2.
	world.At(7, 7).OccupationFlags = 1;
	world.At(8, 6).Level = 2;
	CellStruct expected{-1, -1};
	MapClass::Instance.NearByLocation(expected, CellStruct{7, 7}, 2, -1, MovementZone::Normal, false, 1, 1, false, false,
		false, true, CellStruct{0, 0}, false, false);
	Check("stop: the model's cell", Same(expected, 8, 6));
	jump.Moves = 0;
	jump.JumpjetLocomotionClass::Stop_Moving();
	CoordStruct raised{8 * 256 + 128, 6 * 256 + 128, 0};
	int const raisedFloor = MapClass::Instance.GetZPos(raised);
	Check("stop: the nearest free cell", jump.Moves == 1 && Same(jump.MovedTo, 2176, 1664, raisedFloor));
	// Over a bridge head the bridge's height is added.
	world.At(8, 6).Flags = 0x100;
	jump.JumpjetLocomotionClass::Stop_Moving();
	Check("stop: a bridge head is four levels higher", Same(jump.MovedTo, 2176, 1664, raisedFloor + 416));
	world.At(8, 6).Flags = 0;
	world.At(7, 7).OccupationFlags = 0;

	// A destination reached while flying is given up first.
	jump.DestinationCoords = CoordStruct{300, 400, 500};
	jump.State = JumpjetLocomotionClass::Cruising;
	jump.DestinationReached = true;
	jump.JumpjetLocomotionClass::Stop_Moving();
	Check("stop: the reached destination's cell given up", unit.Unmarks == 1 && Same(unit.LastUnmarked, 300, 400, 500)
		&& !jump.DestinationReached);
	// Not reached, on the ground, or no destination: kept.
	jump.DestinationReached = false;
	jump.JumpjetLocomotionClass::Stop_Moving();
	jump.DestinationReached = true;
	jump.State = JumpjetLocomotionClass::Grounded;
	jump.JumpjetLocomotionClass::Stop_Moving();
	jump.State = JumpjetLocomotionClass::Hovering;
	jump.DestinationCoords = CoordStruct{0, 0, 0};
	jump.JumpjetLocomotionClass::Stop_Moving();
	Check("stop: otherwise nothing given up", unit.Unmarks == 1 && jump.DestinationReached);

	// Nowhere to go (speed type 5 can walk nothing here): the object takes
	// its own health from C4Warhead, and the destination is cleared.
	rig->type.SpeedType = 5;
	MapClass::Instance.NearByLocation(expected, CellStruct{7, 7}, 5, -1, MovementZone::Normal, false, 1, 1, false, false,
		false, true, CellStruct{0, 0}, false, false);
	Check("stop: the model finds nothing", Same(expected, 0, 0));
	jump.DestinationCoords = CoordStruct{10, 20, 30};
	jump.DestinationReached = false;
	jump.Moves = 0;
	jump.JumpjetLocomotionClass::Stop_Moving();
	Check("stop: nowhere, destroyed by C4", jump.Moves == 0 && unit.DamagesReceived == 1 && unit.LastDamage == 200
		&& unit.LastDamageDistance == 0 && unit.LastDamageWarhead == C4 && unit.LastDamageAttacker == nullptr
		&& unit.LastDamageIgnoredDefenses && unit.LastDamagePreventedEscape && unit.LastDamageHouse == nullptr);
	Check("stop: and the destination cleared", Same(jump.DestinationCoords, 0, 0, 0));
	// A dead object is left alone, and so is its destination.
	unit.Health = 0;
	jump.DestinationCoords = CoordStruct{10, 20, 30};
	jump.JumpjetLocomotionClass::Stop_Moving();
	Check("stop: no health, nothing", unit.DamagesReceived == 1 && Same(jump.DestinationCoords, 10, 20, 30));

	jump.Owner = nullptr;
	jump.LinkedTo = nullptr;
	unit.Owner = nullptr;
	InitialValues::g_abc5dc = savedBridge;
	RulesClass::Instance->C4Warhead = nullptr;
}

// --- 0x54B980 ---------------------------------------------------------------

void TestGrounded()
{
	ClearBoard();
	auto rig = std::make_unique<Rig>();
	FakeJumpjet & jump = rig->jump;
	FakeUnit & unit = rig->unit;
	unit.PrimaryFacing.SetCurrent(DirStruct{0x2000, 0});
	jump.LocomotionFacing.SetCurrent(DirStruct{0x6000, 0});
	jump.CurrentSpeed = 3.0;
	jump.MaxSpeed = 4.0;
	jump.CurrentHeight = 7;
	unit.SpeedPercentage = 0.25;

	// Not moving: nothing.
	jump.IsMoving = false;
	jump.Process_Grounded();
	Check("grounded: not moving, nothing", jump.State == JumpjetLocomotionClass::Grounded && jump.CurrentSpeed == 3.0
		&& unit.SpeedPercentage == 0.25 && jump.LocomotionFacing.Current().Raw == 0x6000);

	// Moving: full speed, the body's facing, at rest, climbing to Height;
	// an untracked object joins the aircraft tracker; Ascending.
	jump.IsMoving = true;
	unit.LastFlightMapCoords = CellStruct{0, 0};
	jump.Process_Grounded();
	Check("grounded: full speed", unit.SpeedPercentage == 1.0);
	Check("grounded: the body's facing", jump.LocomotionFacing.Current().Raw == 0x2000);
	Check("grounded: at rest, climbing to Height", jump.CurrentSpeed == 0.0 && jump.MaxSpeed == 0.0
		&& jump.CurrentHeight == 500);
	Check("grounded: tracked at its cell", Same(unit.LastFlightMapCoords, 7, 7));
	Check("grounded: ascending", jump.State == JumpjetLocomotionClass::Ascending);
	AircraftTrackerClass::Instance.Remove(&unit);

	// Already tracked (a last flight cell): not added again.
	jump.State = JumpjetLocomotionClass::Grounded;
	unit.LastFlightMapCoords = CellStruct{3, 4};
	jump.Process_Grounded();
	Check("grounded: a tracked object is not added", Same(unit.LastFlightMapCoords, 3, 4)
		&& jump.State == JumpjetLocomotionClass::Ascending);
	unit.LastFlightMapCoords = CellStruct{0, 0};

	jump.Owner = nullptr;
	jump.LinkedTo = nullptr;
	unit.Owner = nullptr;
}

// The plain destructor: the locomotor underneath is released once.
void TestDestructor()
{
	FakeLocomotion * const under = new FakeLocomotion;
	under->AddRef();
	under->AddRef();
	{
		FakeJumpjet jump;
		jump.Piggybackee = under;
	}
	Check("destructor: the piggybackee released once", under->RefCount == 1);
	{
		FakeJumpjet jump;
	}
	Check("destructor: none underneath, nothing released", under->RefCount == 1);
	under->Release();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestStop();
	TestGrounded();
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
