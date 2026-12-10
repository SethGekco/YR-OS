// The jumpjet's order to move and where it would come down (wave 12b,
// middle range).
// VERIFIES 0x54B1C0 (JumpjetLocomotionClass::Move_To, slot 17)
// VERIFIES 0x54D6D0 (JumpjetLocomotionClass::Landing_Coord (?))
//
// Expected values by hand from the disassembly, on the wave 10a world (16 x
// 16 cells of flat clear ground at level 0, the usable ones around 5, 5):
// clear ground passable at speed type 3 (set here), so the free cell
// nearest an empty one is itself, a vehicle comes down in the
// middle of it, infantry on the sub-position of the quarter it aims at
// (64 or 192 leptons in; a spot within 60 leptons of the middle, or in the
// north-west quarter, gets the first free one of positions 2 to 4 in a
// random order). A bridge is 416 leptons up here (this file's copy, set by
// the test). The linked object records the slots it is asked through.
#include "w10a_world.h"

#include "game/initialvalues.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <vector>

using namespace W10a;

namespace {

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// The TechnoClass constructor appends to TechnoClass::Array: dropped again.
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

// A vehicle (or, with Kind, anything else) that records its slots.
class Flier : public FakeUnit
{
public:
	AbstractType WhatAmI() const override { return Kind; }
	void UnmarkAllOccupationBits(CoordStruct const & coords) override { Unmarked.push_back(coords); }
	void QueueMission(Mission mission, bool start) override
	{
		Log += "queue" + std::to_string(static_cast<int>(mission)) + (start ? "1 " : "0 ");
	}
	bool NextMission() override
	{
		Log += "next ";
		return true;
	}
	AbstractType Kind = AbstractType::Unit;
	std::vector<CoordStruct> Unmarked;
	std::string Log;
};

class Jumpjet : public JumpjetLocomotionClass
{
public:
	bool OPENYR_SYSTEM_CALL Process() override { return false; }
};

struct Rig
{
	Rig()
	{
		Unit.Type = &Type;
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	TechnoArrayGuard Guard;
	UnitTypeClass Type;
	Flier Unit;
	Jumpjet Loco;
};

CoordStruct Middle(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// --- 0x54D6D0 ---------------------------------------------------------------

void TestLanding(World & world)
{
	int & bridge = InitialValues::g_abc5dc;
	int const savedBridge = bridge;
	bridge = 416;
	Rig rig;
	// A vehicle: the middle of the cell, on the ground.
	Check("landing: a vehicle, the middle", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256 + 3, 6 * 256 + 250, 77}), Middle(5, 6)));
	// Infantry: the sub-position of its quarter (south-east: 192, 192;
	// north-east: 192, 64), at least 60 leptons from the middle.
	rig.Unit.Kind = AbstractType::Infantry;
	Check("landing: infantry, south-east", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256 + 200, 6 * 256 + 220, 77}),
		CoordStruct{5 * 256 + 192, 6 * 256 + 192, 0}));
	Check("landing: infantry, north-east", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256 + 220, 6 * 256 + 10, 0}),
		CoordStruct{5 * 256 + 192, 6 * 256 + 64, 0}));
	// No room for infantry (a vehicle in the cell): the zero coordinate.
	world.At(5, 6).OccupationFlags = 0x20;
	Check("landing: infantry, no room", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256 + 220, 6 * 256 + 10, 0}),
		CoordStruct{0, 0, 0}));
	world.At(5, 6).OccupationFlags = 0;
	// No linked object counts as infantry.
	rig.Loco.LinkedTo = nullptr;
	Check("landing: nothing linked", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256 + 220, 6 * 256 + 10, 0}),
		CoordStruct{5 * 256 + 192, 6 * 256 + 64, 0}));
	rig.Loco.LinkedTo = &rig.Unit;
	rig.Unit.Kind = AbstractType::Unit;
	// A bridge head: a bridge up.
	world.At(5, 6).Flags = 0x100;
	Check("landing: on a bridge head", Same(rig.Loco.Landing_Coord(CoordStruct{5 * 256, 6 * 256, 0}),
		CoordStruct{5 * 256 + 128, 6 * 256 + 128, 416}));
	world.At(5, 6).Flags = 0;
	bridge = savedBridge;
}

// --- 0x54B1C0 ---------------------------------------------------------------

void TestMoveTo(World & world)
{
	{
		Rig rig;
		// Nowhere: not moving.
		rig.Loco.IsMoving = true;
		rig.Loco.Move_To(CoordStruct{0, 0, 0});
		Check("move: nowhere", !rig.Loco.IsMoving && Same(rig.Loco.DestinationCoords, CoordStruct{0, 0, 0})
			&& rig.Unit.Unmarked.empty());
		// A vehicle: the middle of the cell, the object's Destination its
		// cell.
		rig.Loco.Move_To(CoordStruct{5 * 256 + 3, 6 * 256 + 250, 77});
		Check("move: a vehicle", rig.Loco.IsMoving && Same(rig.Loco.DestinationCoords, Middle(5, 6))
			&& rig.Unit.Destination == &world.At(5, 6) && rig.Unit.Log.empty());
		// Airborne at a destination reached: its cell is given up first.
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.DestinationReached = true;
		rig.Loco.Move_To(CoordStruct{6 * 256, 5 * 256, 0});
		Check("move: a reached destination given up", rig.Unit.Unmarked.size() == 1 && Same(rig.Unit.Unmarked[0], Middle(5, 6))
			&& !rig.Loco.DestinationReached && Same(rig.Loco.DestinationCoords, Middle(6, 5)));
		// Not when grounded.
		rig.Loco.State = JumpjetLocomotionClass::Grounded;
		rig.Loco.DestinationReached = true;
		rig.Loco.Move_To(CoordStruct{5 * 256, 5 * 256, 0});
		Check("move: grounded, nothing given up", rig.Unit.Unmarked.size() == 1 && rig.Loco.DestinationReached);
		rig.Loco.DestinationReached = false;
	}
	{
		// Coming down: up again; an unloading one guards and goes on.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.Height = 500;
		rig.Loco.CurrentHeight = 12;
		rig.Unit.InAir = true;
		rig.Unit.CurrentMission = Mission::Unload;
		rig.Loco.Move_To(Middle(5, 5));
		Check("move: coming down, up again", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Loco.CurrentHeight == 500
			&& !rig.Unit.InAir && rig.Unit.unknown_bool_B8 && rig.Unit.Log == "queue51 next ");
		// Not unloading: no orders.
		rig.Unit.Log.clear();
		rig.Unit.unknown_bool_B8 = false;
		rig.Unit.CurrentMission = Mission::Guard;
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.Move_To(Middle(5, 5));
		Check("move: coming down, not unloading", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Unit.Log.empty()
			&& !rig.Unit.unknown_bool_B8);
		// Cruising stays cruising.
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.Move_To(Middle(5, 5));
		Check("move: cruising stays", rig.Loco.State == JumpjetLocomotionClass::Cruising);
	}
	{
		// Entering: the destination is `to` itself and the object's
		// Destination is left alone.
		Rig rig;
		rig.Unit.QueuedMission = Mission::Enter;
		rig.Unit.Destination = &world.At(1, 1);
		CoordStruct const to{5 * 256 + 3, 6 * 256 + 250, 77};
		rig.Loco.Move_To(to);
		Check("move: entering (queued)", rig.Loco.IsMoving && Same(rig.Loco.DestinationCoords, to) && rig.Unit.Destination == &world.At(1, 1));
		rig.Unit.QueuedMission = Mission::None;
		rig.Unit.CurrentMission = Mission::Enter;
		rig.Loco.Move_To(to);
		Check("move: entering (running)", Same(rig.Loco.DestinationCoords, to) && rig.Unit.Destination == &world.At(1, 1));
		// A BalloonHover vehicle keeps `to` too, but its Destination is
		// that cell.
		rig.Unit.CurrentMission = Mission::Guard;
		rig.Type.BalloonHover = true;
		rig.Loco.Move_To(to);
		Check("move: balloon", Same(rig.Loco.DestinationCoords, to) && rig.Unit.Destination == &world.At(5, 6));
		rig.Type.BalloonHover = false;
	}
	{
		// Infantry: one of the three outer sub-positions of the middle's
		// cell (the middle one is never handed out by the search).
		Rig rig;
		rig.Unit.Kind = AbstractType::Infantry;
		// Entering: the landing spot all the same (not a vehicle), the
		// object's Destination left alone.
		rig.Unit.QueuedMission = Mission::Enter;
		rig.Loco.Move_To(Middle(5, 6));
		CoordStruct const & at = rig.Loco.DestinationCoords;
		bool const outer = Same(at, CoordStruct{5 * 256 + 192, 6 * 256 + 64, 0}) || Same(at, CoordStruct{5 * 256 + 64, 6 * 256 + 192, 0})
			|| Same(at, CoordStruct{5 * 256 + 192, 6 * 256 + 192, 0});
		Check("move: infantry", rig.Loco.IsMoving && outer && rig.Unit.Destination == nullptr);
	}
}

} // namespace

int main()
{
	World world;
	// The search asks for speed type 3 (hover): clear ground lets it pass.
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[3] = 1.0f;
	TestLanding(world);
	TestMoveTo(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
