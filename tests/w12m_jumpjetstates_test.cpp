// The jumpjet's flight steps (wave 12b, middle range).
// VERIFIES 0x54D820 (JumpjetLocomotionClass::Ground_Height_Ahead (?))
// VERIFIES 0x54BA30 (JumpjetLocomotionClass::Process_Ascending (?))
// VERIFIES 0x54BD30 (JumpjetLocomotionClass::Process_Hovering (?))
// VERIFIES 0x54D0F0 (JumpjetLocomotionClass::Movement_AI (?))
// VERIFIES 0x54BFF0 (JumpjetLocomotionClass::Process_Cruising (?))
// VERIFIES 0x54C550 (JumpjetLocomotionClass::Process_Descending (?))
// VERIFIES 0x54AEC0 (JumpjetLocomotionClass::Process, slot 16)
//
// Expected values by hand from the disassembly, on the wave 10a world (16 x
// 16 cells of flat clear ground at level 0). The top of what stands in a
// cell (CellClass 0x485080, converted in wave 13a) is its floor here: the
// map's LevelHeight is set to 1 so that a cell's level is that height (a
// negative level truncates one higher, so -31 is level -32). The jumpjet's
// own copies make a level 104 leptons and a bridge 416 (set by the test). Facings:
// toward a point due east the states compute 0x3FFF ((0 - pi/2) times
// -10430.06, the executable's constant, truncated); a step along 0x3FFF is
// the angle 0, where the sine table gives 0 and the cosine 1. The wobble
// step and the height it gives (2 pi / 5, entry 1638 of the sine table
// times 40 plus 200, 238.04) are from a Python model of the chopped
// arithmetic. The linked object records its marks, notices and
// discoveries, answers slot 107 with a set value and records slots 99,
// 290 and 291. The turn left (FacingClass 0x4C9530) comes from a facing
// set that far short of the way to the destination, turning one step a
// frame, and a spot is taken by setting its bit (CellClass 0x481130; both
// converted in wave 13a); the crate pick-up (CellClass::CollectCrate
// 0x481A00, real since wave 14b) is seen by a W14m::CrateProbe crate taken
// off the landing cell; Process's Crashing step
// (0x54CA90, converted in wave 13b and verified in w13m_jumpjet_test) is
// seen by its effects (the fall by Crash, state 6 on landing); the ion-sensitive crash
// cannot happen (HouseClass 0x53A130 answers false). A cell is under the
// shroud until its Mapped bit is set.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"
#include "w14m_crateprobe.h"

#include "aircraft/aircrafttrackerclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "saveload/classids.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstring>
#include <string>
#include <utility>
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

// A foot that records its marks (and leaves the map on Up, comes back on
// Down) and the notices sent through its interface at +0x08.
template<class Base>
class Recorder : public Base
{
public:
	bool Mark(MarkType mark) override
	{
		Marks += mark == MarkType::Up ? "up " : mark == MarkType::Down ? "down " : "other ";
		this->IsOnMap = mark == MarkType::Down;
		return true;
	}
	bool Receive_Notice(int code, int value) override
	{
		Notices.emplace_back(code, value);
		return true;
	}
	bool DiscoveredBy(HouseClass * house) override
	{
		++Discoveries;
		LastDiscoverer = house;
		return true;
	}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return Blocked; }
	void UpdatePosition(int how) override { Positions.push_back(how); }
	void UpdateSight(bool, bool, bool, HouseClass *, int) override { ++Sights; }
	void vt_entry_48C(bool, bool, bool, HouseClass *) override { ++SightsTaken; }
	// Slot 109: moved; with HeightFollowsZ its height becomes the new Z
	// (the ground is at 0 here).
	void SetLocation(CoordStruct const & coords) override
	{
		Base::SetLocation(coords);
		if (HeightFollowsZ) {
			this->Height = coords.Z;
		}
	}
	// Slot 30, asked once by each DisplayClass::Submit: counted.
	Layer InWhichLayer() const override
	{
		++LayerAsks;
		return Base::InWhichLayer();
	}
	bool HeightFollowsZ = false;
	mutable int LayerAsks = 0;
	int Discoveries = 0;
	HouseClass * LastDiscoverer = nullptr;
	int Blocked = 0;
	std::vector<int> Positions;
	int Sights = 0;
	int SightsTaken = 0;
	std::string Marks;
	std::vector<std::pair<int, int>> Notices;
};

// Process (slot 16) is called by its qualified name; Stop_Moving (slot 18)
// records (its converted body, 0x54B4D0, is tested by its qualified name).
class Jumpjet : public JumpjetLocomotionClass
{
public:
	bool OPENYR_SYSTEM_CALL Process() override { return false; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	int Stops = 0;
};

CoordStruct Middle(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

// Off the aircraft tracker and, when Process or its Crashing step
// submitted it to a display layer, off that layer too (a destroyed object
// left in a sorted layer is compared with by the next Submit).
void Retire(TechnoClass & object)
{
	AircraftTrackerClass::Instance.Remove(&object);
	if (object.LastLayer != Layer::None) {
		DisplayClass::Instance.Remove(&object);
	}
}

struct Rig
{
	Rig()
	{
		Unit.Type = &Type;
		Unit.Location = Middle(5, 5);
		Unit.IsOnMap = true;
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
		Loco.Speed = 20;
		Loco.Accel = 2.0f;
		Loco.Climb = 5.0f;
		Loco.Crash = 5.0f;
		Loco.NoWobbles = true;
	}
	~Rig() { Retire(Unit); }
	TechnoArrayGuard Guard;
	UnitTypeClass Type;
	Recorder<FakeUnit> Unit;
	Jumpjet Loco;
	LentLocomotor Lent{Unit}; // the unit's own layer (asked when submitted): the ground
};

// The top of a cell: its level, LevelHeight being 1 (a negative level is
// truncated one higher).
void SetTop(World & world, int x, int y, int top)
{
	world.At(x, y).Level = static_cast<char>(top < 0 ? top - 1 : top);
}

void ClearTops(World & world)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			world.At(x, y).Level = 0;
		}
	}
}

// --- 0x54D820 ---------------------------------------------------------------

void TestGroundHeightAhead(World & world)
{
	Rig rig;
	SetTop(world, 5, 5, 30);
	SetTop(world, 6, 5, 80);
	SetTop(world, 5, 4, 7);
	SetTop(world, 6, 4, 50);
	// At rest: the cell underneath.
	CheckIs("ahead: at rest", rig.Loco.Ground_Height_Ahead(), 30);
	world.At(5, 5).Flags = 0x100;
	CheckIs("ahead: at rest on a bridge head", rig.Loco.Ground_Height_Ahead(), 30 + 416);
	world.At(5, 5).Flags = 0;
	rig.Loco.CurrentSpeed = std::nan("");
	CheckIs("ahead: a NaN speed is at rest", rig.Loco.Ground_Height_Ahead(), 30);
	// Moving east (0x4000, eighth 2): the next cell is higher.
	rig.Loco.CurrentSpeed = 1.0;
	rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x4000;
	CheckIs("ahead: higher ahead", rig.Loco.Ground_Height_Ahead(), 80);
	// Lower ahead: the mean, halved toward zero.
	SetTop(world, 6, 5, 11);
	CheckIs("ahead: lower ahead", rig.Loco.Ground_Height_Ahead(), 20);
	SetTop(world, 5, 5, -31);
	SetTop(world, 6, 5, -40);
	CheckIs("ahead: negative mean toward zero", rig.Loco.Ground_Height_Ahead(), -35);
	SetTop(world, 5, 5, 30);
	// North (0, and 0xF000 rounds up to it): the cell above.
	rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0;
	CheckIs("ahead: north", rig.Loco.Ground_Height_Ahead(), (7 + 30) / 2);
	rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0xF000;
	CheckIs("ahead: 0xF000 is north", rig.Loco.Ground_Height_Ahead(), (7 + 30) / 2);
	// 0x1FFF: eighth 1, north-east.
	rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x1FFF;
	CheckIs("ahead: north-east", rig.Loco.Ground_Height_Ahead(), 50);
	// Quirk: a bridge head ahead raises the height underneath.
	SetTop(world, 6, 5, 80);
	rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x4000;
	world.At(6, 5).Flags = 0x100;
	CheckIs("ahead: a bridge ahead raises here", rig.Loco.Ground_Height_Ahead(), (80 + 30 + 416) / 2);
	world.At(6, 5).Flags = 0;
	ClearTops(world);
}

// --- 0x54BA30 ---------------------------------------------------------------

void TestAscending(World & world)
{
	{
		// At the height to climb to, the cell free: it is taken and the
		// jumpjet hovers; the tracker follows it into the new cell.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.CurrentHeight = 100;
		rig.Unit.Height = 120;
		rig.Unit.LastFlightMapCoords = CellStruct{4, 4};
		rig.Loco.Process_Ascending();
		Check("ascending: at height, hovers", rig.Loco.State == JumpjetLocomotionClass::Hovering && world.At(5, 5).Jumpjet == &rig.Unit
			&& rig.Unit.Marks == "up " && rig.Unit.IsOnMap);
		Check("ascending: the tracker's cell", rig.Unit.LastFlightMapCoords.X == 5 && rig.Unit.LastFlightMapCoords.Y == 5);
		world.At(5, 5).Jumpjet = nullptr;
	}
	{
		// Another jumpjet holds the cell: off to a random neighbour,
		// cruising.
		Rig rig;
		Recorder<FakeUnit> other;
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.CurrentHeight = 100;
		rig.Unit.Height = 100;
		rig.Unit.LastFlightMapCoords = CellStruct{5, 5};
		world.At(5, 5).Jumpjet = &other;
		Randomizer copy = ScenarioClass::Instance->Random;
		int const direction = copy.RandomRanged(0, 7);
		static int const dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
		static int const dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		rig.Loco.Process_Ascending();
		Check("ascending: cell taken, to a neighbour", rig.Loco.State == JumpjetLocomotionClass::Cruising
			&& rig.Unit.LastDestinationSet == &world.At(5 + dx[direction], 5 + dy[direction]) && rig.Unit.Marks == "up "
			&& world.At(5, 5).Jumpjet == &other);
		world.At(5, 5).Jumpjet = nullptr;
		Retire(other);
	}
	{
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.Speed = 30;
		rig.Loco.DestinationCoords = Middle(8, 5);
		// A quarter of the way or less: nothing yet.
		rig.Unit.Height = 25;
		rig.Loco.Process_Ascending();
		Check("ascending: below a quarter", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Loco.MaxSpeed == 0.0
			&& rig.Unit.Marks.empty());
		// Past it: full speed ahead, turning toward the destination (due
		// east).
		rig.Unit.Height = 26;
		rig.Loco.Process_Ascending();
		Check("ascending: past a quarter", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Loco.MaxSpeed == 30.0
			&& rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x3FFF && rig.Unit.Notices.empty());
		// Linked to a war factory: notice 0x117B.
		BuildingTypeClass factoryType;
		factoryType.WeaponsFactory = true;
		FakeBuilding factory;
		factory.Type = &factoryType;
		rig.Unit.RadioLinks.Items[0] = &factory;
		rig.Loco.Process_Ascending();
		Check("ascending: out of a war factory", rig.Unit.Notices.size() == 1 && rig.Unit.Notices[0].first == 0x117B
			&& rig.Unit.Notices[0].second == 0);
		factoryType.WeaponsFactory = false;
		rig.Loco.Process_Ascending();
		Check("ascending: another building, no notice", rig.Unit.Notices.size() == 1);
		rig.Unit.RadioLinks.Items[0] = nullptr;
		Retire(factory);
		// Over the destination's cell: cruising from the height reached.
		rig.Loco.DestinationCoords = Middle(5, 5, 40);
		rig.Unit.Height = 60;
		rig.Loco.Process_Ascending();
		Check("ascending: over the destination, cruises", rig.Loco.State == JumpjetLocomotionClass::Cruising && rig.Loco.CurrentHeight == 60
			&& rig.Unit.Marks == "up ");
	}
	{
		// BalloonHover: half the height first, and it keeps climbing over
		// its cell.
		Rig rig;
		rig.Type.BalloonHover = true;
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.DestinationCoords = Middle(5, 5);
		rig.Unit.Height = 50;
		rig.Loco.Process_Ascending();
		Check("ascending: balloon, half way", rig.Loco.MaxSpeed == 0.0);
		rig.Unit.Height = 60;
		rig.Loco.Process_Ascending();
		Check("ascending: balloon over its cell climbs on", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Loco.MaxSpeed == 20.0
			&& rig.Loco.CurrentHeight == 100);
	}
	{
		// A bridge under an object not on it is taken off its height.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Unit.Height = 450;
		world.At(5, 5).Flags = 0x100;
		rig.Loco.Process_Ascending();
		Check("ascending: under a bridge, still climbing", rig.Loco.State == JumpjetLocomotionClass::Ascending && rig.Loco.MaxSpeed == 20.0);
		rig.Unit.OnBridge = true;
		rig.Loco.Process_Ascending();
		Check("ascending: on the bridge, at height", rig.Loco.State == JumpjetLocomotionClass::Hovering);
		world.At(5, 5).Flags = 0;
		world.At(5, 5).Jumpjet = nullptr;
	}
}

// --- 0x54BD30 ---------------------------------------------------------------

void TestHovering(World & world)
{
	{
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.DestinationCoords = Middle(8, 5);
		// Not moving: nothing.
		rig.Loco.Process_Hovering();
		Check("hovering: not moving", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Unit.Marks.empty());
		// Elsewhere: turns toward it, lets its cell go and cruises.
		rig.Loco.IsMoving = true;
		world.At(5, 5).Jumpjet = &rig.Unit;
		rig.Loco.Process_Hovering();
		Check("hovering: away, cruises", rig.Loco.State == JumpjetLocomotionClass::Cruising && world.At(5, 5).Jumpjet == nullptr
			&& rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x3FFF && rig.Unit.Marks == "up ");
		// Its own cell free: the tracker's last cell, held by it, is let go
		// too; a cell another holds is not.
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Unit.LastFlightMapCoords = CellStruct{4, 4};
		world.At(4, 4).Jumpjet = &rig.Unit;
		rig.Loco.Process_Hovering();
		Check("hovering: the last cell let go", world.At(4, 4).Jumpjet == nullptr);
		Recorder<FakeUnit> other;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		world.At(4, 4).Jumpjet = &other;
		rig.Loco.Process_Hovering();
		Check("hovering: another's last cell kept", world.At(4, 4).Jumpjet == &other);
		world.At(4, 4).Jumpjet = nullptr;
	}
	{
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.IsMoving = true;
		rig.Loco.DestinationCoords = Middle(5, 5, 300);
		rig.Loco.Height = 500;
		rig.Loco.CurrentHeight = 120;
		// Over the destination with a target: nothing.
		rig.Unit.Target = &world.At(1, 1);
		rig.Loco.Process_Hovering();
		Check("hovering: a target", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Unit.Marks.empty());
		rig.Unit.Target = nullptr;
		// BalloonHover: hovers on.
		rig.Type.BalloonHover = true;
		rig.Loco.Process_Hovering();
		Check("hovering: balloon", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Unit.Marks == "up " && rig.Loco.CurrentHeight == 120);
		rig.Type.BalloonHover = false;
		rig.Unit.Marks.clear();
		// A simple deployer that deploys to land: at full height.
		rig.Type.IsSimpleDeployer = true;
		rig.Type.DeployToLand = true;
		rig.Loco.Process_Hovering();
		Check("hovering: deploys to land", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Loco.CurrentHeight == 500
			&& rig.Unit.Marks == "up ");
		// In the air: comes down.
		rig.Unit.InAir = true;
		world.At(5, 5).Jumpjet = &rig.Unit;
		rig.Loco.Process_Hovering();
		Check("hovering: in the air, descends", rig.Loco.State == JumpjetLocomotionClass::Descending && world.At(5, 5).Jumpjet == nullptr);
		rig.Unit.InAir = false;
		// A balloon simple deployer that does not deploy to land: gamemd
		// brings it down; LIBRARY Delta6 (Phobos 0.5's fix) hovers on, as
		// any balloon; deploying to land in the air it still comes down.
		rig.Type.DeployToLand = false;
		rig.Type.BalloonHover = true;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.CurrentHeight = 120;
		world.At(5, 5).Jumpjet = &rig.Unit;
		rig.Loco.Process_Hovering();
		Check("hovering: balloon deployer, descends", rig.Loco.State == JumpjetLocomotionClass::Descending);
		Library::Select(Library::Id::Delta6);
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Unit.Marks.clear();
		world.At(5, 5).Jumpjet = &rig.Unit;
		rig.Loco.Process_Hovering();
		Check("hovering: balloon deployer, delta6: hovers on", rig.Loco.State == JumpjetLocomotionClass::Hovering
			&& rig.Loco.CurrentHeight == 120 && rig.Unit.Marks == "up " && world.At(5, 5).Jumpjet == &rig.Unit);
		rig.Type.DeployToLand = true;
		rig.Unit.InAir = true;
		rig.Loco.Process_Hovering();
		Check("hovering: balloon deployer to land in the air, delta6: descends",
			rig.Loco.State == JumpjetLocomotionClass::Descending);
		Library::Clear();
		rig.Unit.InAir = false;
		rig.Type.BalloonHover = false;
		rig.Type.DeployToLand = true;
		world.At(5, 5).Jumpjet = nullptr;
		// Held by a magnetron: a simple deployer is any object; balloon
		// hovers on, without the full height.
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.CurrentHeight = 120;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Type.BalloonHover = true;
		rig.Loco.Process_Hovering();
		Check("hovering: held, balloon", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Loco.CurrentHeight == 120);
		rig.Unit.IsAttackedByLocomotor = false;
		rig.Type.BalloonHover = false;
		rig.Type.IsSimpleDeployer = false;
		rig.Type.DeployToLand = false;
		// Anything else descends; another's cell claim stays.
		Recorder<FakeUnit> other;
		world.At(5, 5).Jumpjet = &other;
		rig.Loco.Process_Hovering();
		Check("hovering: descends", rig.Loco.State == JumpjetLocomotionClass::Descending && world.At(5, 5).Jumpjet == &other);
		world.At(5, 5).Jumpjet = nullptr;
	}
}

// --- 0x54D0F0 ---------------------------------------------------------------

void TestMovement(World & world)
{
	{
		// Cruising east, a step short of the height: onto it exactly, the
		// speed up by Accel, the object 12 leptons on. Hovering and
		// cruising never mark; the IsOnMap flag comes back.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.MaxSpeed = 20.0;
		rig.Loco.CurrentSpeed = 10.0;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
		rig.Unit.Location = Middle(5, 5, 98);
		rig.Unit.Height = 98;
		rig.Loco.Movement_AI();
		Check("movement: cruising speed", rig.Loco.CurrentSpeed == 12.0 && rig.Unit.SpeedPercentage == 0.6 && rig.Loco.CurrentWobbles == 0.0);
		Check("movement: cruising step", Same(rig.Unit.Location, CoordStruct{5 * 256 + 128 + 12, 5 * 256 + 128, 100}));
		Check("movement: cruising marks", rig.Unit.Marks.empty() && rig.Unit.IsOnMap && rig.Unit.Unmarks == 0
			&& rig.Unit.PrimaryFacing.Current().Raw == 0x3FFF);
	}
	{
		// Ascending from the ground under a higher cell ahead: off the
		// cells, the occupation bits given up, Climb up; too low to move on.
		Rig rig;
		SetTop(world, 6, 5, 60);
		rig.Loco.State = JumpjetLocomotionClass::Ascending;
		rig.Loco.MaxSpeed = 20.0;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.Deviation = 40;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
		rig.Unit.OnBridge = true;
		rig.Loco.Movement_AI();
		Check("movement: ascending speed", rig.Loco.CurrentSpeed == 0.0 && rig.Unit.SpeedPercentage == 0x1.9999999999999p-4);
		Check("movement: ascending climbs", Same(rig.Unit.Location, Middle(5, 5, 5)) && rig.Unit.Unmarks == 1
			&& Same(rig.Unit.LastUnmarked, Middle(5, 5)) && !rig.Unit.OnBridge);
		Check("movement: ascending marks", rig.Unit.Marks == "up up down " && rig.Unit.IsOnMap);
		ClearTops(world);
	}
	{
		// LIBRARY Delta4 (Phobos 0.4): a hover held by a locomotor warhead
		// on a bridge, climbing from its hovering height (120 over the
		// deck). gamemd (and Delta 3) leave it OnBridge with its bits; from
		// Delta 4 it leaves the deck as one at height 0 does.
		auto const lifted = [&](Library::Id id, bool select, bool held, int & unmarks, bool & onBridge) {
			Library::Clear();
			if (select) {
				Library::Select(id);
			}
			Rig rig;
			rig.Loco.State = JumpjetLocomotionClass::Ascending;
			rig.Loco.MaxSpeed = 20.0;
			rig.Loco.CurrentHeight = 300;
			rig.Loco.DestinationCoords = Middle(8, 5);
			rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
			rig.Unit.OnBridge = true;
			rig.Unit.IsAttackedByLocomotor = held;
			rig.Unit.Location = Middle(5, 5, 120);
			rig.Unit.Height = 120;
			rig.Loco.Movement_AI();
			unmarks = rig.Unit.Unmarks;
			onBridge = rig.Unit.OnBridge;
			rig.Unit.IsAttackedByLocomotor = false;
			Library::Clear();
		};
		int unmarks = -1;
		bool onBridge = false;
		lifted(Library::Id::Delta4, false, true, unmarks, onBridge);
		Check("lifted hover on a bridge: stays OnBridge", unmarks == 0 && onBridge);
		lifted(Library::Id::Delta3, true, true, unmarks, onBridge);
		Check("lifted hover on a bridge: Delta3 the same", unmarks == 0 && onBridge);
		lifted(Library::Id::Delta4, true, true, unmarks, onBridge);
		Check("lifted hover on a bridge: Delta4 leaves the deck", unmarks == 1 && !onBridge);
		lifted(Library::Id::Delta4, true, false, unmarks, onBridge);
		Check("hover on a bridge, not held: Delta4 as gamemd", unmarks == 0 && onBridge);
	}
	{
		// Hovering over the destination: the wobble, Climb down, slowing
		// by 1.5 Accel.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.NoWobbles = false;
		rig.Loco.Wobbles = 3.0f;
		rig.Loco.Deviation = 40;
		rig.Loco.CurrentHeight = 200;
		rig.Loco.CurrentSpeed = 6.0;
		rig.Loco.DestinationCoords = Middle(5, 5);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
		rig.Unit.Location = Middle(5, 5, 300);
		rig.Loco.Movement_AI();
		Check("movement: hovering wobble", rig.Loco.CurrentWobbles == 0x1.41b2f769cf0e0p+0);
		Check("movement: hovering slows", rig.Loco.CurrentSpeed == 3.0 && rig.Unit.SpeedPercentage == 0.15);
		Check("movement: hovering sinks", Same(rig.Unit.Location, CoordStruct{5 * 256 + 128 + 3, 5 * 256 + 128, 295}) && rig.Unit.Marks.empty());
		// Within Climb of the height (238): exactly onto it.
		rig.Unit.Location = Middle(5, 5, 241);
		rig.Loco.CurrentWobbles = 0.0;
		rig.Loco.Movement_AI();
		CheckIs("movement: hovering onto the height", rig.Unit.Location.Z, 238);
	}
	{
		// Descending: never below the ground; a bridge's deck counts as
		// the ground from Crash under it.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.Climb = 20.0f;
		rig.Loco.CurrentHeight = -50;
		rig.Loco.CurrentSpeed = 1.0;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Unit.Location = Middle(5, 5, 10);
		rig.Loco.Movement_AI();
		Check("movement: not below the ground", Same(rig.Unit.Location, Middle(5, 5, 0)) && rig.Loco.CurrentSpeed == 0.0
			&& rig.Unit.Marks == "up up down ");
		rig.Loco.CurrentHeight = 0;
		rig.Unit.Location = Middle(5, 5, 430);
		world.At(5, 5).Flags = 0x100;
		rig.Loco.Movement_AI();
		CheckIs("movement: onto the bridge", rig.Unit.Location.Z, 416);
		// More than Crash under the deck: the ground below.
		rig.Unit.Location = Middle(5, 5, 410);
		rig.Loco.Movement_AI();
		CheckIs("movement: under the bridge", rig.Unit.Location.Z, 390);
		world.At(5, 5).Flags = 0;
	}
	{
		// Away from the destination's cell and low against the height:
		// stopped. Level with it: nothing changes and nothing is marked
		// beyond the lift.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.MaxSpeed = 10.0;
		rig.Loco.CurrentSpeed = 10.0;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Unit.Location = Middle(5, 5, 100);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
		rig.Loco.Movement_AI();
		Check("movement: level, moves on", rig.Loco.CurrentSpeed == 10.0 && Same(rig.Unit.Location, CoordStruct{5 * 256 + 138, 5 * 256 + 128, 100})
			&& rig.Unit.Marks == "up down ");
		rig.Unit.Location = Middle(5, 5, 49);
		rig.Loco.Movement_AI();
		Check("movement: low, stopped", rig.Loco.CurrentSpeed == 0.0 && Same(rig.Unit.Location, Middle(5, 5, 54)));
	}
	{
		// Infantry with JumpJetTurn hovering at a target faces it; the body
		// keeps its facing. Without the flag the body takes the jumpjet's;
		// held by a magnetron, neither changes.
		TechnoArrayGuard guard;
		InfantryTypeClass type;
		type.JumpJetTurn = true;
		Recorder<FakeInfantry> soldier;
		soldier.Type = &type;
		soldier.Location = Middle(5, 5, 100);
		soldier.Target = &world.At(6, 5);
		soldier.PrimaryFacing.DesiredFacing.Raw = 0x1234;
		Jumpjet loco;
		loco.Owner = &soldier;
		loco.LinkedTo = &soldier;
		loco.Speed = 20;
		loco.NoWobbles = true;
		loco.State = JumpjetLocomotionClass::Hovering;
		loco.CurrentHeight = 100;
		loco.DestinationCoords = Middle(5, 5);
		loco.Movement_AI();
		Check("movement: JumpJetTurn faces the target", loco.LocomotionFacing.Current().Raw == 0x3FFF
			&& soldier.PrimaryFacing.Current().Raw == 0x1234 && Same(soldier.Location, Middle(5, 5, 100)));
		type.JumpJetTurn = false;
		loco.Movement_AI();
		Check("movement: the body follows", soldier.PrimaryFacing.Current().Raw == 0x3FFF);
		soldier.IsAttackedByLocomotor = true;
		loco.LocomotionFacing.DesiredFacing.Raw = 0x2000;
		loco.Movement_AI();
		Check("movement: held, no turn", soldier.PrimaryFacing.Current().Raw == 0x3FFF);
		Retire(soldier);
	}
}

// --- 0x54BFF0 ---------------------------------------------------------------

// Leaves `raw` of the turn toward due east (0x3FFF) to make: the facing
// stands that far short of it, at rest, turning one step a frame, so that
// right after the state's new desired facing it is still where it started
// (FacingClass 0x4C9530 then answers `raw`).
void Turned(Rig & rig, unsigned short raw)
{
	FacingClass & facing = rig.Loco.LocomotionFacing;
	facing.ROT.Raw = 1;
	facing.DesiredFacing.Raw = static_cast<unsigned short>(0x3FFF - raw);
	facing.StartFacing = facing.DesiredFacing;
	facing.RotationTimer.TimeLeft = 0;
}

void TestCruising(World & world)
{
	auto setup = [](Rig & rig, CoordStruct destination) {
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.TurnRate = 4;
		rig.Loco.Height = 400;
		rig.Loco.CurrentHeight = 123;
		rig.Loco.CurrentSpeed = 7.0;
		rig.Loco.DestinationCoords = destination;
		Turned(rig, 0);
	};
	{
		// Far off: full speed at full height, turning toward it; the
		// tracker follows.
		Rig rig;
		setup(rig, Middle(12, 5));
		rig.Unit.LastFlightMapCoords = CellStruct{4, 4};
		rig.Loco.Process_Cruising();
		Check("cruising: far", rig.Loco.MaxSpeed == 20.0 && rig.Loco.CurrentHeight == 400 && rig.Loco.State == JumpjetLocomotionClass::Cruising
			&& rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x3FFF);
		Check("cruising: the tracker's cell", rig.Unit.LastFlightMapCoords.X == 5 && rig.Unit.LastFlightMapCoords.Y == 5);
		// Within the turning distance (20 * 50 / 4 = 250): half the speed,
		// three quarters of the height.
		setup(rig, CoordStruct{5 * 256 + 128 + 200, 5 * 256 + 128, 0});
		Turned(rig, 0x0A00); // (20 + 1) / 2 = 10 of 256: not past 5 TurnRates
		rig.Loco.Process_Cruising();
		Check("cruising: turning distance", rig.Loco.MaxSpeed == 10.0 && rig.Loco.CurrentHeight == 300);
		Turned(rig, 0x1600); // (44 + 1) / 2 = 22: past 20
		rig.Loco.Process_Cruising();
		Check("cruising: turning distance, turning", rig.Loco.MaxSpeed == 4.0);
		Turned(rig, 0xFF00); // (510 + 1) / 2 = 255
		rig.Loco.Process_Cruising();
		Check("cruising: a small turn the other way is a big one", rig.Loco.MaxSpeed == 4.0);
		Turned(rig, 0xFFC0); // (511 + 1) / 2 = 256, kept to 8 bits: 0
		rig.Loco.Process_Cruising();
		Check("cruising: the wrap to 0", rig.Loco.MaxSpeed == 10.0);
		// With a target the height is kept.
		rig.Unit.Target = &world.At(1, 1);
		rig.Loco.CurrentHeight = 123;
		rig.Loco.Process_Cruising();
		Check("cruising: a target keeps the height", rig.Loco.CurrentHeight == 123);
		rig.Unit.Target = nullptr;
		// Within two steps (40): a quarter, half the height; a tenth while
		// turning more than TurnRate.
		setup(rig, CoordStruct{5 * 256 + 128 + 30, 5 * 256 + 128, 0});
		Turned(rig, 0x0300); // 3
		rig.Loco.Process_Cruising();
		Check("cruising: within two steps", rig.Loco.MaxSpeed == 5.0 && rig.Loco.CurrentHeight == 200);
		Turned(rig, 0x0500); // 5
		rig.Loco.Process_Cruising();
		Check("cruising: within two steps, turning", rig.Loco.MaxSpeed == 2.0);
		// Within a step: an eighth.
		setup(rig, CoordStruct{5 * 256 + 128 + 30, 5 * 256 + 128, 0});
		rig.Loco.Speed = 40;
		rig.Loco.Process_Cruising();
		Check("cruising: within a step", rig.Loco.MaxSpeed == 5.0 && rig.Loco.CurrentHeight == 200);
		// The destination's cell on water: the full height.
		world.At(5, 5).Land = LandType::Water;
		rig.Loco.Process_Cruising();
		Check("cruising: over water", rig.Loco.CurrentHeight == 400);
		world.At(5, 5).Land = LandType::Beach;
		rig.Loco.CurrentHeight = 1;
		rig.Loco.Process_Cruising();
		Check("cruising: over a beach", rig.Loco.CurrentHeight == 400);
		world.At(5, 5).Land = LandType::Clear;
		// A slow one turning hard: a fifth of the speed, at least 1.
		setup(rig, CoordStruct{5 * 256 + 128 + 100, 5 * 256 + 128, 0});
		rig.Loco.Speed = 4;
		rig.Loco.TurnRate = 1;
		Turned(rig, 0x0400); // 4, past 5? no
		rig.Loco.Process_Cruising();
		Check("cruising: slow", rig.Loco.MaxSpeed == 2.0);
		Turned(rig, 0x0600); // 6
		rig.Loco.Process_Cruising();
		Check("cruising: slow, turning, at least 1", rig.Loco.MaxSpeed == 1.0);
	}
	{
		// Arrived (within 20): stopped on the spot; descends.
		Rig rig;
		setup(rig, CoordStruct{5 * 256 + 140, 5 * 256 + 120, 0});
		rig.Unit.Location = Middle(5, 5, 300);
		rig.Loco.Process_Cruising();
		Check("cruising: arrived, descends", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Loco.CurrentHeight == 0
			&& rig.Loco.CurrentSpeed == 0.0 && rig.Loco.MaxSpeed == 0.0 && Same(rig.Unit.Location, CoordStruct{5 * 256 + 140, 5 * 256 + 120, 300})
			&& rig.Unit.IsOnMap && rig.Unit.Marks.empty());
		// With a target, the cell free: takes it and hovers.
		setup(rig, Middle(5, 5));
		rig.Unit.Target = &world.At(1, 1);
		rig.Loco.Process_Cruising();
		Check("cruising: arrived with a target, hovers", rig.Loco.State == JumpjetLocomotionClass::Hovering && world.At(5, 5).Jumpjet == &rig.Unit
			&& rig.Loco.CurrentHeight == 123 && rig.Unit.Marks == "up ");
		world.At(5, 5).Jumpjet = nullptr;
		rig.Unit.Target = nullptr;
		// A balloon, the cell held by another: a random neighbour, still
		// cruising, at full height.
		Recorder<FakeUnit> other;
		world.At(5, 5).Jumpjet = &other;
		rig.Type.BalloonHover = true;
		setup(rig, Middle(5, 5));
		Randomizer copy = ScenarioClass::Instance->Random;
		int const direction = copy.RandomRanged(0, 7);
		static int const dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
		static int const dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		rig.Loco.Process_Cruising();
		Check("cruising: arrived balloon, to a neighbour", rig.Loco.State == JumpjetLocomotionClass::Cruising
			&& rig.Unit.LastDestinationSet == &world.At(5 + dx[direction], 5 + dy[direction]) && rig.Loco.CurrentHeight == 400);
		world.At(5, 5).Jumpjet = nullptr;
		rig.Type.BalloonHover = false;
		// A simple deployer that deploys to land: hovers at Height. (The
		// cell it held above is forgotten first: a foot taking again the
		// cell it holds, FootClass 0x4E00B0, lets it go.)
		rig.Unit.CurrentJumpjetMapCoords = Jumpjet_NoCell;
		rig.Type.IsSimpleDeployer = true;
		rig.Type.DeployToLand = true;
		setup(rig, Middle(5, 5));
		rig.Loco.Process_Cruising();
		Check("cruising: arrived deployer, hovers", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Loco.CurrentHeight == 400
			&& world.At(5, 5).Jumpjet == &rig.Unit);
		world.At(5, 5).Jumpjet = nullptr;
		rig.Type.IsSimpleDeployer = false;
		rig.Type.DeployToLand = false;
		// A magnetron's catch: set down and let go.
		rig.Unit.IsAttackedByLocomotor = true;
		other.LocomotorTarget = &rig.Unit;
		rig.Unit.LocomotorSource = &other;
		setup(rig, Middle(5, 5));
		rig.Loco.Process_Cruising();
		Check("cruising: arrived held, let go", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Loco.CurrentHeight == 0
			&& rig.Unit.LocomotorSource == nullptr && other.LocomotorTarget == nullptr);
		rig.Unit.IsAttackedByLocomotor = false;
		Retire(other);
	}
}

// --- 0x54C550 ---------------------------------------------------------------

void TestDescending(World & world)
{
	// The destination's spot starts free: no occupation bits in its cell.
	auto setup = [&world](Rig & rig, CoordStruct destination) {
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.Height = 400;
		rig.Loco.CurrentHeight = 123;
		rig.Loco.DestinationCoords = destination;
		rig.Loco.DestinationReached = false;
		rig.Loco.IsMoving = true;
		world.At(5, 5).OccupationFlags = 0;
		world.At(5, 5).AltOccupationFlags = 0;
	};
	// Spot 4; taken when bit 0x10 (1 << 4) of the cell's flags is set
	// (0x481130).
	CoordStruct const southEast{5 * 256 + 200, 5 * 256 + 200, 0};
	unsigned const spot4 = 0x10;
	{
		// Over water: up again, taking its cell and hovering at Height.
		Rig rig;
		setup(rig, southEast);
		rig.Unit.Height = 50;
		world.At(5, 5).Land = LandType::Water;
		rig.Loco.Process_Descending();
		Check("descending: water, hovers", rig.Loco.State == JumpjetLocomotionClass::Hovering && rig.Loco.CurrentHeight == 400
			&& world.At(5, 5).Jumpjet == &rig.Unit && rig.Unit.Marks == "up " && rig.Unit.IsOnMap);
		world.At(5, 5).Jumpjet = nullptr;
		rig.Unit.CurrentJumpjetMapCoords = Jumpjet_NoCell;
		// The cell held by another: cruising to a random neighbour of its
		// own cell.
		Recorder<FakeUnit> other;
		world.At(5, 5).Jumpjet = &other;
		world.At(5, 5).Land = LandType::Beach;
		setup(rig, southEast);
		Randomizer copy = ScenarioClass::Instance->Random;
		int const direction = copy.RandomRanged(0, 7);
		static int const dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
		static int const dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
		rig.Loco.Process_Descending();
		Check("descending: beach, held cell, cruises", rig.Loco.State == JumpjetLocomotionClass::Cruising
			&& rig.Unit.LastDestinationSet == &world.At(5 + dx[direction], 5 + dy[direction]) && rig.Loco.CurrentHeight == 123);
		world.At(5, 5).Jumpjet = nullptr;
		Retire(other);
		// Entering something: water does not matter, nor the spot.
		setup(rig, southEast);
		rig.Unit.QueuedMission = Mission::Enter;
		world.At(5, 5).OccupationFlags = spot4;
		rig.Loco.Process_Descending();
		Check("descending: entering", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Loco.Stops == 0 && !rig.Loco.DestinationReached
			&& rig.Loco.CurrentHeight == 0);
		rig.Unit.QueuedMission = Mission::None;
		world.At(5, 5).Land = LandType::Clear;
		world.At(5, 5).OccupationFlags = 0;
	}
	{
		Rig rig;
		rig.Unit.Height = 50;
		// The spot taken and not claimed: it stops.
		setup(rig, southEast);
		world.At(5, 5).OccupationFlags = spot4;
		rig.Loco.Process_Descending();
		Check("descending: spot taken, stops", rig.Loco.Stops == 1 && !rig.Loco.DestinationReached
			&& rig.Loco.CurrentHeight == 123);
		// Over a bridge head the bridge's bits are asked (the ground's spot
		// is free, the bridge's taken).
		world.At(5, 5).Flags = 0x100;
		world.At(5, 5).OccupationFlags = 0;
		world.At(5, 5).AltOccupationFlags = spot4;
		rig.Loco.Process_Descending();
		Check("descending: a bridge's spot", rig.Loco.Stops == 2 && !rig.Loco.DestinationReached);
		world.At(5, 5).Flags = 0;
		world.At(5, 5).AltOccupationFlags = 0;
		// Free: claimed once, the occupation bit set; still above the
		// ground, so no more.
		setup(rig, southEast);
		rig.Loco.Process_Descending();
		Check("descending: spot claimed", rig.Loco.DestinationReached && (world.At(5, 5).OccupationFlags & 0x20) != 0
			&& rig.Loco.CurrentHeight == 0 && rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Loco.Stops == 2);
		world.At(5, 5).OccupationFlags = 0;
		// Claimed: taken or not, no stop and no second claim.
		world.At(5, 5).OccupationFlags = spot4;
		rig.Loco.Process_Descending();
		Check("descending: already claimed", rig.Loco.Stops == 2 && world.At(5, 5).OccupationFlags == spot4);
		// A vehicle may always come down in the middle (spot 0, which
		// 0x481130 never calls free).
		setup(rig, Middle(5, 5));
		rig.Loco.Process_Descending();
		Check("descending: spot 0 for a vehicle", rig.Loco.Stops == 2 && rig.Loco.DestinationReached);
		world.At(5, 5).OccupationFlags = 0;
		// The cell refusing it: above 2 always, 2 before the claim.
		setup(rig, southEast);
		rig.Unit.Blocked = 3;
		rig.Loco.Process_Descending();
		Check("descending: cell refuses (3)", rig.Loco.Stops == 3);
		rig.Unit.Blocked = 2;
		rig.Loco.Process_Descending();
		Check("descending: cell refuses (2)", rig.Loco.Stops == 4);
		rig.Loco.DestinationReached = true;
		rig.Loco.Process_Descending();
		Check("descending: 2 after the claim", rig.Loco.Stops == 4);
		// Not over a bridge head's cell, where the cell is not asked.
		setup(rig, southEast);
		rig.Unit.Blocked = 3;
		world.At(5, 5).Flags = 0x100;
		rig.Loco.Process_Descending();
		Check("descending: a bridge head lets it", rig.Loco.Stops == 4 && rig.Loco.DestinationReached);
		world.At(5, 5).Flags = 0;
		world.At(5, 5).OccupationFlags = 0;
		world.At(5, 5).AltOccupationFlags = 0;
		rig.Unit.Blocked = 0;
		// A simple deployer turns to DeployDir (0 without the rules
		// field).
		rig.Type.IsSimpleDeployer = true;
		setup(rig, southEast);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x4000;
		rig.Loco.Process_Descending();
		Check("descending: deployer turns", rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0);
		rig.Type.IsSimpleDeployer = false;
		world.At(5, 5).OccupationFlags = 0;
	}
	{
		// Landed: put on the destination, stopped, Grounded; the cell and
		// the tracker let go, a crate picked up, the sight moved.
		Rig rig;
		rig.Type.DeployToLand = true;
		setup(rig, CoordStruct{5 * 256 + 100, 5 * 256 + 90, 0});
		rig.Unit.IsAlive = true;
		rig.Unit.InLimbo = false;
		rig.Unit.InAir = true;
		rig.Unit.IsCrashing = true;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.Location = Middle(5, 5, 0);
		rig.Unit.SpeedPercentage = 0.5;
		world.At(5, 5).Jumpjet = &rig.Unit;
		W14m::CrateProbe probe;
		probe.Put(world.At(5, 5), true);
		rig.Loco.Process_Descending();
		Check("descending: landed", rig.Loco.State == JumpjetLocomotionClass::Grounded && Same(rig.Unit.Location, CoordStruct{5 * 256 + 100, 5 * 256 + 90, 0})
			&& Same(rig.Loco.DestinationCoords, CoordStruct{0, 0, 0}) && !rig.Loco.IsMoving && !rig.Loco.DestinationReached
			&& rig.Unit.SpeedPercentage == 0.0 && rig.Unit.Marks == "up down ");
		Check("descending: landed, told", rig.Unit.Positions.size() == 1 && rig.Unit.Positions[0] == 2 && rig.Unit.LastDestinationSet == nullptr
			&& rig.Unit.SightsTaken == 1 && rig.Unit.Sights == 1 && !probe.HasCrate(world.At(5, 5))
			&& world.At(5, 5).Jumpjet == nullptr);
		Check("descending: landed, flags", rig.Unit.IsLetGoByLocomotor && !rig.Unit.IsBeingManipulated && !rig.Unit.IsCrashing
			&& !rig.Unit.InAir && !rig.Unit.OnBridge);
		world.At(5, 5).OccupationFlags = 0;
	}
	{
		// Dead: down, but not Grounded, and nothing after the orders.
		Rig rig;
		setup(rig, Middle(5, 5));
		W14m::CrateProbe probe;
		probe.Put(world.At(5, 5), true);
		rig.Loco.Process_Descending();
		Check("descending: landed dead", rig.Loco.State == JumpjetLocomotionClass::Descending && !rig.Loco.IsMoving && rig.Unit.Sights == 0
			&& probe.HasCrate(world.At(5, 5)) && rig.Unit.Positions.size() == 1);
		W14m::CrateProbe::Clear(world.At(5, 5));
		world.At(5, 5).OccupationFlags = 0;
		// Held by a magnetron: not moved, no spot asked.
		Rig held;
		setup(held, southEast);
		held.Unit.IsAttackedByLocomotor = true;
		held.Unit.Location = Middle(5, 5, 0);
		held.Loco.Process_Descending();
		Check("descending: held, not moved", Same(held.Unit.Location, Middle(5, 5, 0)) && !held.Loco.IsMoving);
	}
	{
		// Under a bridge (not on it), the bridge's height is taken off:
		// down on the bridge, on it.
		Rig rig;
		setup(rig, Middle(5, 5, 416));
		rig.Unit.Height = 416;
		world.At(5, 5).Flags = 0x100;
		rig.Loco.Process_Descending();
		Check("descending: onto a bridge", rig.Unit.OnBridge && rig.Unit.Location.Z == 416 && !rig.Loco.IsMoving);
		world.At(5, 5).Flags = 0;
		world.At(5, 5).OccupationFlags = 0;
		world.At(5, 5).AltOccupationFlags = 0;
	}
}

// --- 0x54AEC0 ---------------------------------------------------------------

void TestProcess(World & world)
{
	HouseClass house;
	{
		// At rest: nothing at all.
		Rig rig;
		rig.Unit.Owner = &house;
		rig.Unit.IsAlive = true;
		rig.Loco.State = JumpjetLocomotionClass::Hovering;
		rig.Loco.CurrentSpeed = 4.0;
		Check("process: at rest", !rig.Loco.JumpjetLocomotionClass::Process() && rig.Loco.CurrentSpeed == 4.0
			&& rig.Unit.LastLayer == Layer::None && rig.Unit.Location.Z == 0);
		// Moving (Is_Moving_Now: crashing) but dead: the flight step only.
		rig.Loco.State = JumpjetLocomotionClass::Crashing;
		rig.Unit.IsAlive = false;
		Check("process: dead", !rig.Loco.JumpjetLocomotionClass::Process() && rig.Loco.CurrentSpeed == 1.0
			&& rig.Unit.Location.Z == 0);
		// Alive: the state's step (the Crashing step: down by Crash, 5, and
		// on the ground, state 6 and told 0x117C).
		rig.Unit.IsAlive = true;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: crashing", rig.Unit.Location.Z == -5 && rig.Loco.State == JumpjetLocomotionClass::Crashed
			&& !rig.Unit.Notices.empty() && rig.Unit.Notices.back() == std::make_pair(0x117C, 0));
		std::size_t const notices = rig.Unit.Notices.size();
		rig.Unit.Location.Z = 0;
		// Descending (to the zero coordinate, spot 0, claimed; still in
		// the air).
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Unit.Height = 30;
		rig.Loco.CurrentHeight = 77;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: descending", rig.Loco.CurrentHeight == 0 && rig.Loco.DestinationReached
			&& rig.Loco.State == JumpjetLocomotionClass::Descending);
		world.At(0, 0).OccupationFlags = 0;
		rig.Unit.Height = 0;
		rig.Loco.DestinationReached = false;
		// Cruising (far off, the zero coordinate): full speed.
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.TurnRate = 4;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: cruising", rig.Loco.MaxSpeed == 20.0 && rig.Unit.Notices.size() == notices);
		// State 6: no step.
		rig.Loco.State = JumpjetLocomotionClass::Crashed;
		rig.Loco.MaxSpeed = 0.0;
		CoordStruct const still = rig.Unit.Location;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: state 6", rig.Loco.MaxSpeed == 0.0 && Same(rig.Unit.Location, still)
			&& rig.Unit.Notices.size() == notices);
		// Grounded, told to move: its step lifts off.
		rig.Loco.State = JumpjetLocomotionClass::Grounded;
		rig.Loco.IsMoving = true;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: grounded lifts off", rig.Loco.State == JumpjetLocomotionClass::Ascending);
	}
	{
		// Crashing above the ground: falls (and the Crashing step runs: down
		// by Crash, still in the air).
		Rig rig;
		rig.Unit.Owner = &house;
		rig.Unit.IsAlive = true;
		rig.Unit.IsCrashing = true;
		rig.Unit.Height = 50;
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.TurnRate = 4;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: crashing falls", rig.Loco.State == JumpjetLocomotionClass::Crashing && rig.Loco.CurrentHeight == -5
			&& rig.Unit.Location.Z == -5 && rig.Loco.MaxSpeed == 0.0);
		// Held by a magnetron away from its cell's centre: pulled to it
		// (and, 10 leptons off, the Cruising step arrives there and sets
		// it down, after the flight step climbed it Climb toward 7).
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.CurrentHeight = 7;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.Location = CoordStruct{5 * 256 + 138, 5 * 256 + 128, 0};
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: held, to the centre", rig.Loco.State == JumpjetLocomotionClass::Descending && Same(rig.Loco.DestinationCoords, Middle(5, 5))
			&& Same(rig.Unit.Location, Middle(5, 5, 5)) && rig.Loco.CurrentHeight == 0);
		// Held at the centre: falls (the flight step first lowers it Climb,
		// 5 to 0; the Crashing step held: no speed, down by Crash to -5,
		// Crash one more).
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: held at the centre falls", rig.Loco.State == JumpjetLocomotionClass::Crashing
			&& rig.Unit.Location.Z == -5 && rig.Loco.Crash == 6.0f && rig.Loco.CurrentSpeed == 0.0);
		// On the ground: no fall (the Cruising step, arrived, descends).
		rig.Unit.IsAttackedByLocomotor = false;
		rig.Unit.Height = 0;
		rig.Loco.State = JumpjetLocomotionClass::Cruising;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: crashing on the ground", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Loco.Crash == 6.0f);
	}
	{
		// Infantry falls playing AirDeathStart.
		TechnoArrayGuard guard;
		InfantryTypeClass type;
		Recorder<FakeInfantry> soldier;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.IsAlive = true;
		soldier.IsCrashing = true;
		soldier.Height = 50;
		soldier.Location = Middle(5, 5);
		LentLocomotor lent(soldier); // its own layer (asked when submitted): the ground
		Jumpjet loco;
		loco.Owner = &soldier;
		loco.LinkedTo = &soldier;
		loco.Speed = 20;
		loco.NoWobbles = true;
		loco.State = JumpjetLocomotionClass::Cruising;
		loco.JumpjetLocomotionClass::Process();
		Check("process: infantry falls", loco.State == JumpjetLocomotionClass::Crashing && soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::AirDeathStart && !soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		Retire(soldier);
	}
	{
		// Another house's selected object under the shroud is deselected,
		// and not discovered; out of it, it stays selected and the player
		// discovers it.
		Rig rig;
		rig.Unit.Owner = &house;
		rig.Unit.IsAlive = true;
		rig.Unit.IsSelected = true;
		rig.Loco.State = JumpjetLocomotionClass::Crashing;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: shrouded, deselected", !rig.Unit.IsSelected && rig.Unit.Discoveries == 0);
		world.At(5, 5).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		rig.Unit.IsSelected = true;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: in sight, discovered", rig.Unit.IsSelected && rig.Unit.Discoveries == 1 && rig.Unit.LastDiscoverer == HouseClass::CurrentPlayer);
		rig.Unit.DiscoveredByCurrentPlayer = true;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: already discovered", rig.Unit.Discoveries == 1);
		rig.Unit.DiscoveredByCurrentPlayer = false;
		// The player's own: neither.
		HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = &house;
		world.At(5, 5).AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: the player's own", rig.Unit.IsSelected && rig.Unit.Discoveries == 1);
		HouseClass::CurrentPlayer = savedPlayer;
		rig.Unit.IsSelected = false;
	}
	{
		// A live object whose layer changes (the flight step lowers it Climb,
		// 5, then the Crashing step Crash: from the top layer, at or above
		// Height, to the air below it) is
		// submitted to the display again: the ground layer, its FootClass
		// answer without a locomotor. The step submits it once itself (its
		// Remove/Submit pair), so a Submit more is one more layer asked.
		Rig rig;
		rig.Unit.Owner = &house;
		rig.Unit.IsAlive = true;
		rig.Unit.DiscoveredByCurrentPlayer = true;
		rig.Unit.HeightFollowsZ = true;
		rig.Unit.Location = Middle(5, 5, 300);
		rig.Unit.Height = 300;
		rig.Loco.Height = 290;
		rig.Loco.State = JumpjetLocomotionClass::Crashing;
		int const asked = rig.Unit.LayerAsks;
		rig.Loco.JumpjetLocomotionClass::Process();
		int const sameLayer = rig.Unit.LayerAsks - asked;
		Check("process: same layer (300 to 290, the top)", rig.Unit.Height == 290 && rig.Loco.In_Which_Layer() == Layer::Top
			&& sameLayer >= 1);
		rig.Loco.Crash = 10.0f;
		int const asked2 = rig.Unit.LayerAsks;
		rig.Loco.JumpjetLocomotionClass::Process();
		Check("process: new layer (275, the air), submitted again", rig.Unit.Height == 275
			&& rig.Loco.In_Which_Layer() == Layer::Air && rig.Unit.LayerAsks - asked2 == sameLayer + 1
			&& rig.Unit.LastLayer == Layer::Ground && LayerArray[2].FindItemIndex(&rig.Unit) != -1);
		DisplayClass::Instance.Remove(&rig.Unit);
	}
}

} // namespace

namespace {

// LIBRARY Delta4 (Phobos 0.4): a grounded jumpjet starting to move keeps
// the body's facing; gamemd's first step gave it the locomotor's.
void TestGroundedFacing()
{
	HouseTypeClass & country = *new HouseTypeClass("JJFACE"); // kept
	HouseClass house;
	house.Type = &country;
	for (int series = 0; series < 2; ++series) {
		Rig rig;
		rig.Unit.Owner = &house;
		rig.Unit.IsAlive = true;
		rig.Unit.PrimaryFacing.SetCurrent(DirStruct{0x1234, 0});
		rig.Loco.LocomotionFacing.SetCurrent(DirStruct{0x4000, 0});
		rig.Loco.State = JumpjetLocomotionClass::Grounded;
		rig.Loco.IsMoving = true;
		Library::Clear();
		Library::Select(series == 0 ? Library::Id::Delta3 : Library::Id::Delta4);
		rig.Loco.JumpjetLocomotionClass::Process();
		if (series == 0) {
			Check("delta3: the locomotor's old facing", rig.Unit.PrimaryFacing.Current().Raw == 0x4000);
		} else {
			Check("delta4: the body's facing kept", rig.Unit.PrimaryFacing.Current().Raw == 0x1234
				&& rig.Loco.LocomotionFacing.Current().Raw == 0x1234);
		}
		Library::Clear();
	}
	house.Type = nullptr;
}

} // namespace

// Library Delta 6 (Phobos 0.5) jumpjet climbing: [General]
// JumpjetClimbPredictHeight= (5 cells ahead), JumpjetClimbWithoutCutOut=
// (no stop when low) and JumpjetClimbIgnoreBuilding= with the TechnoType's
// own; Delta 5 keeps gamemd's.
// LIBRARY Delta6 the locomotor warhead's Jumpjet*= keys (Phobos 0.5).
void TestDelta6Lift()
{
	WarheadTypeClass & lifter = *new WarheadTypeClass("D6LIFTER"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D6PLAINWH"); // kept
	lifter.IsLocomotor = plain.IsLocomotor = true;
	lifter.Locomotor = plain.Locomotor = ClassIds::JumpjetLocomotion;
	CCINIClass rules;
	rules.WriteString("D6LIFTER", "JumpjetSpeed", "33");
	rules.WriteString("D6LIFTER", "JumpjetTurnRate", "7");
	rules.WriteString("D6LIFTER", "JumpjetClimb", "1.5");
	rules.WriteString("D6LIFTER", "JumpjetHeight", "1");
	rules.WriteString("D6LIFTER", "JumpjetNoWobbles", "no");
	auto select = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		Library::Read_Warhead_Type(&lifter, &rules);
		Library::Read_Warhead_Type(&plain, &rules);
	};
	Rig rig;
	rig.Loco.TurnRate = 4;
	rig.Loco.Height = 500;
	ILocomotion * const lent = rig.Unit.Locomotor;
	rig.Unit.Locomotor = &rig.Loco;
	auto same = [&](int speed, int turn, float climb, int height, bool noWobbles) {
		return rig.Loco.Speed == speed && rig.Loco.TurnRate == turn && rig.Loco.Climb == climb
			&& rig.Loco.Height == height && rig.Loco.NoWobbles == noWobbles && rig.Loco.Crash == 5.0f
			&& rig.Loco.Accel == 2.0f;
	};
	select(Library::Id::Delta5);
	Library::Delta6::Lift_Locomotor(&rig.Unit, &lifter);
	Check("delta5 lift keys: the type's", same(20, 4, 5.0f, 500, true));
	select(Library::Id::Delta6);
	Library::Delta6::Lift_Locomotor(&rig.Unit, &plain);
	Check("delta6 a warhead without them: the type's", same(20, 4, 5.0f, 500, true));
	Library::Delta6::Lift_Locomotor(&rig.Unit, &lifter);
	Check("delta6 the warhead's: speed, turn, climb, height floored at two levels, wobbles; the rest kept",
		same(33, 7, 1.5f, InitialValues::g_abc5e8 * 2, false));
	lifter.Locomotor = ClassIds::HoverLocomotion;
	rig.Loco.Speed = 20;
	Library::Delta6::Lift_Locomotor(&rig.Unit, &lifter);
	Check("delta6 another locomotor's warhead: nothing", rig.Loco.Speed == 20);
	lifter.Locomotor = ClassIds::JumpjetLocomotion;
	// 0.5-alpha2's fix: a converted jumpjet takes the new type's
	// JumpjetSpeed= (Gamma11::Change_Type calls Jumpjet_Converted); before
	// Delta 6 the old speed stays; not a warhead's locomotor.
	UnitTypeClass faster;
	faster.JumpjetSpeed = 45;
	select(Library::Id::Delta5);
	rig.Loco.Speed = 20;
	Library::Delta6::Jumpjet_Converted(&rig.Unit, &faster);
	Check("delta5 converted: the old JumpjetSpeed", rig.Loco.Speed == 20);
	select(Library::Id::Delta6);
	rig.Unit.LocomotorSource = &rig.Unit;
	Library::Delta6::Jumpjet_Converted(&rig.Unit, &faster);
	Check("delta6 converted under a warhead's jumpjet: kept", rig.Loco.Speed == 20);
	rig.Unit.LocomotorSource = nullptr;
	Library::Delta6::Jumpjet_Converted(&rig.Unit, &faster);
	Check("delta6 converted: the new type's JumpjetSpeed", rig.Loco.Speed == 45);
	rig.Unit.Locomotor = lent;
	Library::Clear();
}

void TestDelta6Climb(World & world)
{
	auto select = [&](Library::Id id, CCINIClass & rules, TechnoTypeClass * type) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		if (type != nullptr) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	{
		// Moving east from (5, 5) at 30: the next cell lower (11), a hill
		// four cells on (90), another six on (120, not seen; a level is a char).
		Rig rig;
		ClearTops(world);
		SetTop(world, 5, 5, 30);
		SetTop(world, 6, 5, 11);
		SetTop(world, 9, 5, 90);
		SetTop(world, 11, 5, 120);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x4000;
		CCINIClass rules;
		rules.WriteString("General", "JumpjetClimbPredictHeight", "yes");
		select(Library::Id::Delta5, rules, nullptr);
		CheckIs("delta5 PredictHeight: gamemd's, the next cell", rig.Loco.Ground_Height_Ahead(), (11 + 30) / 2);
		select(Library::Id::Delta6, rules, nullptr);
		CheckIs("delta6 PredictHeight: the hill four cells on", rig.Loco.Ground_Height_Ahead(), 90);
		SetTop(world, 10, 5, 110);
		CheckIs("delta6 PredictHeight: five cells on", rig.Loco.Ground_Height_Ahead(), 110);
		SetTop(world, 9, 5, 0);
		SetTop(world, 10, 5, 0);
		CheckIs("delta6 PredictHeight: not six", rig.Loco.Ground_Height_Ahead(), (11 + 30) / 2);
		world.At(8, 5).Flags = 0x100;
		CheckIs("delta6 PredictHeight: a bridge deck ahead", rig.Loco.Ground_Height_Ahead(), 416);
		world.At(8, 5).Flags = 0;
		rig.Loco.CurrentSpeed = 0.0;
		SetTop(world, 9, 5, 90);
		CheckIs("delta6 PredictHeight: at rest, the cell underneath", rig.Loco.Ground_Height_Ahead(), 30);
		ClearTops(world);
	}
	{
		// A building 100 high on the next cell (11): gamemd climbs to 111;
		// ignoring buildings, the mean of the floors.
		Rig rig;
		ClearTops(world);
		SetTop(world, 5, 5, 30);
		SetTop(world, 6, 5, 11);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x4000;
		std::strcpy(rig.Type.ID, "W12MCLIMB");
		BuildingTypeClass tall;
		tall.Height = 100;
		FakeBuilding block;
		block.Type = &tall;
		CellClass & cell = world.At(6, 5);
		ObjectClass * const savedFirst = cell.FirstObject;
		cell.FirstObject = &block;
		block.NextObject = nullptr;
		bool const savedActive = Game::IsActive;
		Game::IsActive = true;
		CCINIClass none;
		select(Library::Id::Delta6, none, &rig.Type);
		CheckIs("delta6 without keys: gamemd's, over the building", rig.Loco.Ground_Height_Ahead(), 111);
		CCINIClass general;
		general.WriteString("General", "JumpjetClimbIgnoreBuilding", "yes");
		select(Library::Id::Delta6, general, &rig.Type);
		CheckIs("delta6 IgnoreBuilding: the building's height 0", rig.Loco.Ground_Height_Ahead(), (11 + 30) / 2);
		general.WriteString("W12MCLIMB", "JumpjetClimbIgnoreBuilding", "no");
		select(Library::Id::Delta6, general, &rig.Type);
		CheckIs("delta6 IgnoreBuilding: the type's no over the general yes", rig.Loco.Ground_Height_Ahead(), 111);
		CCINIClass own;
		own.WriteString("W12MCLIMB", "JumpjetClimbIgnoreBuilding", "yes");
		select(Library::Id::Delta6, own, &rig.Type);
		CheckIs("delta6 IgnoreBuilding: the type's own", rig.Loco.Ground_Height_Ahead(), (11 + 30) / 2);
		select(Library::Id::Delta5, own, &rig.Type);
		CheckIs("delta5 IgnoreBuilding: gamemd's", rig.Loco.Ground_Height_Ahead(), 111);
		Game::IsActive = savedActive;
		cell.FirstObject = savedFirst;
		Retire(block);
		ClearTops(world);
	}
	{
		// Low against the height away from the destination: gamemd stops;
		// without the cut-out it climbs and moves on.
		Rig rig;
		rig.Loco.State = JumpjetLocomotionClass::Descending;
		rig.Loco.CurrentHeight = 100;
		rig.Loco.MaxSpeed = 10.0;
		rig.Loco.CurrentSpeed = 10.0;
		rig.Loco.DestinationCoords = Middle(8, 5);
		rig.Unit.Location = Middle(5, 5, 49);
		rig.Loco.LocomotionFacing.DesiredFacing.Raw = 0x3FFF;
		CCINIClass rules;
		rules.WriteString("General", "JumpjetClimbWithoutCutOut", "yes");
		select(Library::Id::Delta6, rules, nullptr);
		rig.Loco.Movement_AI();
		Check("delta6 WithoutCutOut: climbs and moves on", rig.Loco.CurrentSpeed == 10.0
			&& Same(rig.Unit.Location, CoordStruct{5 * 256 + 138, 5 * 256 + 128, 54}));
		select(Library::Id::Delta5, rules, nullptr);
		rig.Unit.Location = Middle(5, 5, 49);
		rig.Loco.Movement_AI();
		Check("delta5 WithoutCutOut: gamemd's stop", rig.Loco.CurrentSpeed == 0.0 && Same(rig.Unit.Location, Middle(5, 5, 54)));
	}
	Library::Clear();
}

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	World world;
	int & level = InitialValues::g_abc5e8;
	int & bridge = InitialValues::g_abc5dc;
	int const savedLevel = level;
	int const savedBridge = bridge;
	level = 104;
	bridge = 416;
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 1;
	TestGroundHeightAhead(world);
	TestAscending(world);
	TestHovering(world);
	TestMovement(world);
	TestCruising(world);
	TestDescending(world);
	TestProcess(world);
	TestGroundedFacing();
	TestDelta6Climb(world);
	TestDelta6Lift();
	level = savedLevel;
	bridge = savedBridge;
	Unsorted::LevelHeight = savedLevelHeight;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
