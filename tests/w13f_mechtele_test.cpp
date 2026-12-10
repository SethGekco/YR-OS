// VERIFIES 0x5B0060
// VERIFIES 0x5B17B0
// VERIFIES 0x718100
// VERIFIES 0x719BF0
// VERIFIES 0x514D90
// The walker's step and head-to cell, the chrono locomotor's move order and
// its warp timer, the hovercraft's move order (wave 13a), on the wave 10a
// ground. Expected values by hand from the disassembly; the crate pick-up
// (CellClass::CollectCrate 0x481A00, real since wave 14b) is seen through
// W14m::CrateProbe's crates (taken, or refused with the cell and the
// collector's house noted); the walk step (0x5B01C0,
// verified in w13m_mech_test) and the hovercraft's path step (0x5164D0)
// and next cell (0x514F70, both verified in w13m_hover_test), converted in
// wave 13b, run, seen by their effects (the hovercraft's on a walker that
// cannot reach the destination, slot 179 answering no, and on one with a
// path);
// the warp search (0x718B70, converted in wave 13b) runs. The warp timer's target search
// (TechnoClass::Look_For_Target, 0x709480, converted in wave 13b) runs;
// the look itself (slot 231) is answered and recorded by the walker.
#include "w13f_common.h"
#include "w14m_crateprobe.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// A vehicle whose occupation marks are recorded.
struct Walkee : Vehicle
{
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarksSet;
		LastMarked = coords;
	}
	bool IsParalyzed() const override { return Paralyzed; }
	// Slot 231: scripted when LookScripted (the threat recorded, LookAnswer
	// answered), else TechnoClass's body.
	bool TargetAndEstimateDamage(CoordStruct * coords, unsigned threat) override
	{
		if (!LookScripted) {
			return TechnoClass::TargetAndEstimateDamage(coords, threat);
		}
		Looks.push_back(threat);
		return LookAnswer;
	}
	bool LookScripted = false;
	bool LookAnswer = false;
	std::vector<unsigned> Looks;
	int MarksSet = 0;
	CoordStruct LastMarked{};
	bool Paralyzed = false;
	// Slot 179: scripted when ZoneScripted (asked, recorded, no), else
	// the unit's body.
	bool IsInSameZoneAsCoords(CoordStruct const & coords) override
	{
		if (!ZoneScripted) {
			return Vehicle::IsInSameZoneAsCoords(coords);
		}
		++ZoneAsked;
		LastZoneCoords = coords;
		return false;
	}
	bool ZoneScripted = false;
	int ZoneAsked = 0;
	CoordStruct LastZoneCoords{};
};

struct Walker : ConcreteLocomotion<MechLocomotionClass>
{
	long OPENYR_SYSTEM_CALL Load(IStream *) override { return 0; }
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestMech()
{
	world->Reset();
	Walkee foot;
	Place(foot, Centre(5, 5));
	Walker loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	// Process: the walk step (converted in wave 13b, verified in
	// w13m_mech_test; with nowhere to go it stops the walker: a speed above
	// 0 set to 0, unflagged at +0x68A), then whether moving.
	foot.SpeedPercentage = 0.5;
	foot.ShouldScanForTarget = true;
	loco.IsMoving = true;
	Check("process: moving", loco.Process() && foot.SpeedPercentage == 0.0 && !foot.ShouldScanForTarget);
	loco.IsMoving = false;
	foot.SpeedPercentage = 0.5;
	Check("process: still", !loco.Process() && foot.SpeedPercentage == 0.0);

	// Set_Head_To_Coord.
	W14m::CrateProbe probe;
	HouseClass house; // a refused crate's unit is made for the collector's house
	int const ground = MapClass::Instance.GetZPos(Centre(6, 6));
	probe.Put(world->At(6, 6), true);
	Check("head: a free cell", loco.Set_Head_To_Coord(Centre(6, 6)));
	Check("head: headed for, at the ground's height", Same(loco.HeadToCoord, Centre(6, 6, ground)));
	Check("head: its crate picked up", !probe.HasCrate(world->At(6, 6)) && probe.Refused.empty());
	Check("head: marked there, nothing unmarked", foot.MarksSet == 1 && Same(foot.LastMarked, loco.HeadToCoord)
		&& foot.Unmarks == 0);
	// The next one: the old mark goes first.
	Check("head: the next cell", loco.Set_Head_To_Coord(Centre(7, 6)));
	Check("head: the old cell unmarked", foot.Unmarks == 1 && Same(foot.LastUnmarked, Centre(6, 6, ground))
		&& foot.MarksSet == 2 && Same(foot.LastMarked, Centre(7, 6, ground)));
	// Refused (no crate pick-up allowed): no cell, marked where it stands.
	foot.Owner = &house;
	probe.Put(world->At(8, 6), false);
	Check("head: refused", !loco.Set_Head_To_Coord(Centre(8, 6)));
	Check("head refused: the crate of that cell, for the object's house", probe.Refused.size() == 1
		&& probe.Refused[0].X == 8 && probe.Refused[0].Y == 6 && probe.Houses.size() == 1 && probe.Houses[0] == &house);
	Check("head refused: no cell, marked where it is", Same(loco.HeadToCoord, CoordStruct{0, 0, 0})
		&& foot.Unmarks == 2 && foot.MarksSet == 3 && Same(foot.LastMarked, foot.Location));
	// Refused and dead: nothing marked.
	foot.IsAlive = false;
	probe.Put(world->At(8, 6), false);
	Check("head: refused and dead", !loco.Set_Head_To_Coord(Centre(8, 6)) && probe.Refused.size() == 2
		&& foot.MarksSet == 3 && foot.Unmarks == 2);
	foot.IsAlive = true;
	foot.Owner = nullptr;
	// Allowed but in limbo: refused the same way.
	foot.InLimbo = true;
	probe.Put(world->At(8, 6), true);
	Check("head: in limbo", !loco.Set_Head_To_Coord(Centre(8, 6)) && !probe.HasCrate(world->At(8, 6))
		&& foot.MarksSet == 4 && Same(loco.HeadToCoord, CoordStruct{0, 0, 0}));
	foot.InLimbo = false;
	// The zero coordinate: no height looked up; cell (0, 0) asked; the
	// zero coordinate as the cell: marked where it is, false.
	probe.Put(world->At(0, 0), true);
	Check("head: the zero coordinate", !loco.Set_Head_To_Coord(CoordStruct{0, 0, 0}));
	Check("head zero: the cell (0, 0) asked, marked where it is", !probe.HasCrate(world->At(0, 0))
		&& Same(foot.LastMarked, foot.Location));
	// A bridge cell under an object more than three levels up: on the
	// bridge (the copies computed at startup: the bridge four levels).
	int const level = InitialValues::g_abee50;
	CheckIs("the bridge's height copy is four levels", InitialValues::g_abee44, level * 4);
	world->At(6, 7).Flags |= 0x100u;
	foot.Location.Z = ground + 3 * level + 1;
	Check("head: onto the bridge", loco.Set_Head_To_Coord(Centre(6, 7)));
	int const bridgeGround = MapClass::Instance.GetZPos(Centre(6, 7));
	CheckIs("head: on the bridge", loco.HeadToCoord.Z, bridgeGround + InitialValues::g_abee44);
	foot.Location.Z = bridgeGround + 3 * level;
	Check("head: just three levels up, under it", loco.Set_Head_To_Coord(Centre(6, 7))
		&& loco.HeadToCoord.Z == bridgeGround);
	world->At(6, 7).Flags &= ~0x100u;
	foot.Location.Z = 0;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

void TestTeleport()
{
	world->Reset();
	Walkee foot;
	Place(foot, Centre(5, 5));
	UnitTypeClass walkerType;
	foot.Type = &walkerType;
	TeleportLocomotionClass loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	// The warp search (Find_Destination 0x718B70) is converted (wave 13b):
	// the cell question it asks (slot 107) is scripted.
	foot.OccupiedScripted = true;
	foot.Occupied = 0;
	// Under EMP: the destination forgotten, nothing searched.
	foot.Destination = &world->At(9, 9);
	foot.EMPLockRemaining = 5;
	loco.Move_To(Centre(8, 8));
	Check("move: under EMP, the destination forgotten", foot.Destination == nullptr && foot.OccupiedAsked == 0
		&& foot.MarksSet == 0 && foot.Unmarks == 0 && !loco.Moving && foot.DestinationsSet == 0);
	foot.EMPLockRemaining = 0;
	// Nothing found (the zero coordinate is no spot): no destination (slot
	// 288 with none); marked where it stands.
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("move: nothing found, no destination", !loco.Moving && foot.DestinationsSet == 1
		&& foot.LastDestinationSet == nullptr);
	Check("move: nothing found, marked where it stands", foot.MarksSet == 1 && Same(foot.LastMarked, foot.Location));
	// Found: moving to the cell's centre on the ground.
	CoordStruct const found = Centre(9, 8, MapClass::Instance.GetZPos(Centre(9, 8)));
	loco.Move_To(Centre(9, 8));
	Check("move: found, moving there", loco.Moving && Same(loco.MovingDestination, found) && Same(loco.LastCoords, found)
		&& foot.DestinationsSet == 1 && foot.OccupiedAsked == 1 && Same(foot.LastMarked, found));
	loco.Moving = false;
	loco.MovingDestination = CoordStruct{0, 0, 0};
	// An infantry being unlimboed: the cell's content scattered (an empty
	// cell: nothing to see), then the search: a sub-position in the cell
	// (the south-east one for that spot).
	// The soldier's own cell question is InfantryClass's (0x51BF90, wave
	// 20b): it reads the soldier's type and the ground's cost for its
	// speed type (Foot), set walkable for clear ground here.
	float & footCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	float const savedFootCost = footCost;
	footCost = 1.0f;
	FakeInfantry soldier;
	soldier.Type = new InfantryTypeClass; // never deleted
	Place(soldier, Centre(5, 6));
	soldier.UnlimboingInfantry = true;
	loco.Owner = &soldier;
	loco.LinkedTo = &soldier;
	loco.LastCoords = CoordStruct{0, 0, 0};
	loco.Move_To(CoordStruct{7 * 256 + 230, 7 * 256 + 230, 0});
	Check("move: an infantry, searched", loco.Moving && loco.MovingDestination.X == 7 * 256 + 192
		&& loco.MovingDestination.Y == 7 * 256 + 192);
	footCost = savedFootCost;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	loco.Moving = false;
	foot.OccupiedScripted = false;

	// The warp timer. The target search looks (ShouldLookForTarget) for an
	// armed type that may acquire targets and has OpportunityFire, of a
	// computer house.
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	WeaponTypeClass gun;
	walkerType.CanPassiveAquire = true;
	walkerType.OpportunityFire = true;
	walkerType.Weapon[0].WeaponType = &gun;
	foot.Type = &walkerType;
	foot.Owner = &house;
	foot.LookScripted = true;
	std::vector<unsigned> & looked = foot.Looks;
	Unsorted::CurrentFrame = 100;
	loco.Timer.StartTime = 95;
	loco.Timer.TimeLeft = 10;
	loco.State = 2;
	foot.WarpingOut = true;
	foot.Target = nullptr;
	loco.Warp_Timer_AI();
	Check("timer running: nothing", foot.WarpingOut && loco.State == 2 && looked.empty() && foot.EnterIdles == 0);
	loco.Timer.TimeLeft = 5;
	foot.TargetingTimer.StartTime = 100;
	foot.TargetingTimer.TimeLeft = 50;
	loco.Warp_Timer_AI();
	Check("timer out: no longer warping, the state on", !foot.WarpingOut && loco.State == 3);
	Check("timer out: looked for a target (threat 1), none, idle", looked.size() == 1 && looked[0] == 1 && foot.EnterIdles == 1
		&& !foot.LastEnterIdleInitial && foot.LastEnterIdleUnused);
	Check("timer out: the targeting timer hurried (4 to 8 frames)", foot.TargetingTimer.StartTime == 100
		&& foot.TargetingTimer.TimeLeft >= 4 && foot.TargetingTimer.TimeLeft <= 8);
	// Found one: not idle; state 0 stays.
	foot.LookAnswer = true;
	loco.State = 0;
	loco.Warp_Timer_AI();
	Check("timer out, a target found: not idle", looked.size() == 2 && foot.EnterIdles == 1 && loco.State == 0);
	// With a target: nothing looked for.
	foot.Target = &world->At(7, 7);
	loco.Timer.StartTime = -1;
	loco.Timer.TimeLeft = 0;
	loco.Warp_Timer_AI();
	Check("timer stopped at 0, a target: not looked for", looked.size() == 2 && foot.EnterIdles == 1);
	foot.Target = nullptr;
	foot.Type = nullptr;
	foot.Owner = nullptr;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

void TestHover()
{
	world->Reset();
	Walkee foot;
	Place(foot, Centre(5, 5));
	// A type for the position update the path step reaches (FootClass's
	// slot 99, converted in wave 17b, asks it for SensorsSight).
	UnitTypeClass hoverType;
	foot.Type = &hoverType;
	// UnitClass's slot 99 (converted in wave 21b) asks the owner's
	// country (the sight slots 290 and 291) and the first radio link: an
	// owner and an empty one-entry link vector.
	HouseTypeClass hoverCountry;
	HouseClass hoverHouse;
	hoverHouse.Type = &hoverCountry;
	foot.Owner = &hoverHouse;
	TechnoClass * hoverLinks[1] = {nullptr};
	foot.RadioLinks.Items = hoverLinks;
	foot.RadioLinks.Capacity = 1;
	foot.RadioLinks.IsAllocated = false;
	FakeHover loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	loco.Powered = true;
	// The hovercraft's own locomotor: the position update asks it whether
	// the vehicle moves, unchecked (FIX UnitPositionNoLocomotor).
	foot.Locomotor = &loco;
	// The path step, taken, asks slot 179 twice (the path request, then
	// itself) and starts the path delay ([General] PathDelay 0.5 minutes:
	// 450 frames), dropping the unreachable destination (slot 288 with
	// null).
	foot.ZoneScripted = true;
	double const savedDelay = RulesClass::Instance->PathDelay;
	RulesClass::Instance->PathDelay = 0.5;
	auto stepTaken = [&](int asked, CoordStruct const & to) {
		return foot.ZoneAsked == asked && Same(foot.LastZoneCoords, to) && foot.PathDelayTimer.StartTime == Unsorted::CurrentFrame
			&& foot.PathDelayTimer.TimeLeft == 450 && foot.LastDestinationSet == nullptr;
	};
	// The next cell's crate pick-up (real since wave 14b): a crate on the
	// cell east of the hovercraft, the first cell of its path, shows when
	// it is picked up.
	W14m::CrateProbe probe;
	probe.Put(world->At(6, 5), true);
	auto noCrateAsked = [&] { return probe.HasCrate(world->At(6, 5)); };
	CoordStruct const zero{0, 0, 0};
	int const ground = MapClass::Instance.GetZPos(Centre(8, 8));
	// Paralyzed: only the destination taken (its height not looked up).
	foot.Paralyzed = true;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8, 77));
	Check("hover paralyzed: the destination as given, nothing else", Same(loco.MovingDestination, Centre(8, 8, 77))
		&& foot.ZoneAsked == 0 && Same(loco.HeadToCoord, zero));
	foot.Paralyzed = false;
	// Resting (MaxSpeed 0): full speed, a step, the next cell (no path:
	// the path step again, which waits for its delay: nothing more).
	foot.SpeedPercentage = 0.5;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8, 77));
	Check("hover resting: at the ground's height", Same(loco.MovingDestination, Centre(8, 8, ground)));
	Check("hover resting: full speed, the step, no next cell", foot.SpeedPercentage == 1.0
		&& stepTaken(2, Centre(8, 8, ground)) && Same(loco.HeadToCoord, zero) && noCrateAsked() && loco.MaxSpeed == 0.0);
	// Over a bridge cell: the deck's height (four levels up).
	world->At(9, 8).Flags |= 0x100u;
	loco.HoverLocomotionClass::Move_To(Centre(9, 8));
	CheckIs("hover bridge: on the deck", loco.MovingDestination.Z,
		MapClass::Instance.GetZPos(Centre(9, 8)) + InitialValues::g_a8f1b4);
	world->At(9, 8).Flags &= ~0x100u;
	CheckIs("hover bridge: the deck is four levels", InitialValues::g_a8f1b4, 4 * InitialValues::g_a8f1c0);
	// The zero coordinate: taken, nothing more.
	foot.ZoneAsked = 0;
	loco.HoverLocomotionClass::Move_To(CoordStruct{0, 0, 0});
	Check("hover zero: nothing more", foot.ZoneAsked == 0 && noCrateAsked() && loco.MovingDestination.X == 0
		&& loco.MovingDestination.Y == 0);
	// No power (on the ground): nothing more.
	loco.Powered = false;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover unpowered: nothing more", foot.ZoneAsked == 0 && noCrateAsked()
		&& Same(loco.MovingDestination, Centre(8, 8, ground)));
	loco.Powered = true;
	// Moving with a cell to head to: nothing more.
	loco.MaxSpeed = 0.5;
	loco.HeadToCoord = Centre(6, 5, ground);
	foot.SpeedPercentage = 0.5;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover moving, heading somewhere: nothing more", foot.ZoneAsked == 0 && noCrateAsked() && loco.MaxSpeed == 0.5
		&& foot.SpeedPercentage == 0.5);
	// Moving, heading nowhere: MaxSpeed 1.0, then as resting (the path
	// delay over).
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	foot.PathDelayTimer.TimeLeft = 0;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover moving, heading nowhere: full speed, a step, no next cell", loco.MaxSpeed == 1.0
		&& foot.SpeedPercentage == 1.0 && stepTaken(2, Centre(8, 8, ground)) && Same(loco.HeadToCoord, zero) && noCrateAsked());
	// With a path (east twice) and a free cell (slot 107 answers 0): the
	// path step leaves it; headed to the next cell east, its crate looked
	// at, the cell claimed (on the playfield), the path up a step.
	int const marks = foot.MarksSet;
	foot.PathDirections[0] = 2;
	foot.PathDirections[1] = 2;
	foot.OccupiedScripted = true;
	foot.Occupied = 0;
	foot.IsInPlayfield = true;
	foot.ZoneAsked = 0;
	loco.MaxSpeed = 0.0;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	CoordStruct const east = Centre(6, 5, MapClass::Instance.GetZPos(Centre(6, 5)));
	Check("hover with a path: headed east", Same(loco.HeadToCoord, east) && !probe.HasCrate(world->At(6, 5))
		&& foot.ZoneAsked == 0);
	// Slot 107 asked for the cell east only: the position update
	// (UnitClass's slot 99, converted in wave 21b: a vehicle standing
	// still where it may not stand blows up) asks the locomotor first,
	// which is moving (a destination is set), so it asks nothing more.
	CheckIs("hover with a path: slot 107 once", foot.OccupiedAsked, 1);
	Check("hover with a path: the ask for the cell east", foot.LastOccupiedCell == &world->At(6, 5));
	Check("hover with a path: claimed, the path up a step", foot.MarksSet == marks + 1 && Same(foot.LastMarked, east)
		&& foot.PathDirections[0] == 2 && foot.PathDirections[1] == 0 && foot.PathDirections[23] == -1);
	foot.OccupiedScripted = false;
	loco.HeadToCoord = zero;
	loco.MovingDestination = CoordStruct{0, 0, 0};
	RulesClass::Instance->PathDelay = savedDelay;
	foot.Type = nullptr;
	foot.Owner = nullptr;
	foot.RadioLinks.Items = nullptr;
	foot.RadioLinks.Capacity = 0;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
	foot.Locomotor = nullptr;
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestMech();
	TestTeleport();
	TestHover();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
