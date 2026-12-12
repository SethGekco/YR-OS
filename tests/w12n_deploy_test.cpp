// VERIFIES 0x739AC0
// VERIFIES 0x739CD0
// VERIFIES 0x738D30
// VERIFIES 0x743A50
// Expected values by hand from the pseudocode and the disassembly: a
// simple deployer's deploy (0x739AC0) and undeploy (0x739CD0) with their
// animation, the search for a clear spot before deploying into a building
// (GotoClearSpot 0x738D30, the placement question, slot 42, answered by
// the building type's local subclass) and the scatter (slot 93, 0x743A50;
// where the unit is going is FootClass::GetDestination's answer, the
// locomotor's heading, which the test's motor scripts). The house palette
// of the animation is TechnoClass::GetRemapColour's (0x705D70): the scheme
// of the house's colour, a scheme of the test's whose light convert is a
// stand-in. Random draws are predicted with a copy of the scenario's
// generator. On the bare 16 x 16 ground a free cell is its own nearest
// free place.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"

using namespace W12n;

namespace {

World * world = nullptr;

struct Placement
{
	int Asked = 0;
	CellStruct Last{-1, -1};
	BuildingTypeClass const * Self = nullptr;
	HouseClass * Owner = reinterpret_cast<HouseClass *>(1);
	CellStruct Accept{-100, -100};
};

// A building type whose placement question (slot 42) the test answers:
// yes at Accept only, every question recorded.
struct ScriptedYard : BuildingTypeClass
{
	bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const override
	{
		++Asked->Asked;
		Asked->Last = *cell;
		Asked->Self = this;
		Asked->Owner = owner;
		return cell->X == Asked->Accept.X && cell->Y == Asked->Accept.Y;
	}
	Placement * Asked = nullptr;
};

struct Things
{
	HouseClass House;
	UnitTypeClass Type;
	AnimTypeClass Deploying;
	ScriptedYard Yard;
	Vehicle Unit;
	Motor Loco;
};

// Only compared, never read: the light convert of the house's colour
// scheme (made in main, last in ColorScheme::Array).
int paletteStandIn = 0;
LightConvertClass * const Palette = reinterpret_cast<LightConvertClass *>(&paletteStandIn);
ColorScheme * scheme = nullptr;

// A simple deployer at (5, 5) on the ground, idle, guarding.
void Ready(Things & t)
{
	world->Reset();
	t.Type.IsSimpleDeployer = true;
	t.Type.DeployingAnim = nullptr;
	t.Type.DeployToLand = false;
	t.Type.DeploySound = -1;
	t.Type.UndeploySound = -1;
	t.Type.DeploysInto = nullptr;
	t.Type.SpeedType = 2;
	t.Type.Strength = 100;
	t.Deploying.Start = 2;
	t.Deploying.End = 6;
	t.Deploying.Rate = 3;
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = &t.Loco;
	t.Loco.RefCount = 1; // the holder's reference
	t.Unit.Height = 0;
	t.Unit.InAir = false;
	t.Unit.Deployed = false;
	t.Unit.Deploying = false;
	t.Unit.Undeploying = false;
	t.Unit.DeployAnim = nullptr;
	t.Unit.Destination = nullptr;
	t.Unit.Target = nullptr;
	t.Unit.unknown_bool_6AF = false;
	t.Unit.Unloading = false;
	t.Unit.Disguised = false;
	t.Unit.CurrentMission = Mission::Guard;
	t.Unit.QueuedMission = Mission::None;
	t.Unit.PrimaryFacing = FacingClass(4);
	t.Unit.DestinationsSet = 0;
	t.Unit.LastDestinationSet = nullptr;
	t.Unit.Marks = 0;
	t.Unit.OccupiedScripted = true;
	t.Unit.Occupied = 0;
	t.Unit.OccupiedAsked = 0;
	t.Loco.Powered = true;
	t.Loco.Id = ClassID{};
	t.Loco.HeadScripted = false;
	t.Loco.HeadAsked = 0;
	t.House.ColorSchemeIndex = scheme->ArrayIndex - 1;
	// FootClass::GetDestination (0x4DBDF0, wave 12b) asks the locomotor
	// where the unit is heading (slot 6, the linked unit's Location for the
	// base): the motor is linked as Link_To_Object would.
	t.Loco.Link_To_Object(&t.Unit);
	Place(t.Unit, Centre(5, 5));
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = true;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Paralyzed = false;
}

// The animation made by the test goes again, and the unit forgets it.
void Forget(Things & t, int anims, int destroyed)
{
	t.Unit.DeployAnim = nullptr;
	// SetOwnerObject put each in the ground layer; the game takes an
	// animation off the display (Limbo) before it is deleted, the test
	// deletes them directly. A stale entry only held where the next
	// animation got the same block back (glibc), not on Windows' heap.
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		DisplayClass::Instance.Remove(AnimClass::Array.Items[i]);
	}
	DropAnims(anims, destroyed);
}

void TestDeploy(Things & t)
{
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t);
	t.Type.IsSimpleDeployer = false;
	t.Unit.Deploy();
	Check("deploy: not a simple deployer: nothing", !t.Unit.Deployed && !t.Unit.Deploying);

	Ready(t);
	t.Unit.Height = 10;
	t.Unit.Deploy();
	Check("deploy: in the air without DeployToLand: nothing", !t.Unit.Deployed && !t.Unit.InAir);

	Ready(t);
	t.Unit.Height = 10;
	t.Type.DeployToLand = true;
	t.Unit.Deploy();
	Check("deploy: in the air with DeployToLand: marked in the air only", t.Unit.InAir && !t.Unit.Deployed
		&& !t.Unit.Deploying);

	Ready(t);
	t.Unit.InAir = true;
	t.Unit.Deploy();
	Check("deploy: flagged in the air on the ground: nothing", !t.Unit.Deployed && !t.Unit.Deploying);

	Ready(t);
	t.Unit.Deploy();
	Check("deploy: no animation: deployed at once", t.Unit.Deployed && !t.Unit.Deploying);
	CheckIs("deploy: no animation made", AnimClass::Array.Count, anims);

	Ready(t);
	t.Unit.Deployed = true;
	t.Type.DeployingAnim = &t.Deploying;
	t.Unit.Deploy();
	Check("deploy: already deployed: nothing", !t.Unit.Deploying && t.Unit.DeployAnim == nullptr);

	Ready(t);
	t.Type.DeployingAnim = &t.Deploying;
	t.Unit.Animation.Value = 0;
	t.Unit.Deploy();
	Check("deploy: deploying", t.Unit.Deploying && !t.Unit.Deployed);
	Check("deploy: the animation made", AnimClass::Array.Count == anims + 1 && t.Unit.DeployAnim == AnimClass::Array.Items[anims]);
	if (t.Unit.DeployAnim != nullptr) {
		AnimClass const & anim = *t.Unit.DeployAnim;
		Check("deploy: of the type, forward", anim.Type == &t.Deploying && !anim.Reverse);
		Check("deploy: following the unit", anim.OwnerObject == &t.Unit);
		Check("deploy: in the house's palette", anim.LightConvert == Palette);
	}
	CheckIs("deploy: body animation from Start", t.Unit.Animation.Value, 2);
	CheckIs("deploy: at its rate", t.Unit.Animation.Rate, 3);
	CheckIs("deploy: timer started", t.Unit.Animation.Timer.StartTime, Unsorted::CurrentFrame);
	CheckIs("deploy: timer length", t.Unit.Animation.Timer.TimeLeft, 3);

	// End + Start - 1 = 7 finishes it.
	t.Unit.Animation.Value = 6;
	t.Unit.Deploy();
	Check("deploy: frame 6: still deploying", t.Unit.Deploying && !t.Unit.Deployed);
	Check("deploy: no second animation", AnimClass::Array.Count == anims + 1);
	t.Unit.Animation.Value = 7;
	t.Unit.Deploy();
	Check("deploy: frame 7: deployed", t.Unit.Deployed && !t.Unit.Deploying);
	Forget(t, anims, destroyed);
}

void TestUndeploy(Things & t)
{
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Ready(t);
	t.Unit.Undeploy();
	Check("undeploy: not deployed: nothing", !t.Unit.Deployed && !t.Unit.Undeploying);

	Ready(t);
	t.Unit.Deployed = true;
	t.Unit.Disguised = true;
	int const flashes = t.Unit.RadarFlashes;
	t.Unit.Undeploy();
	Check("undeploy: no animation: at once", !t.Unit.Deployed && !t.Unit.Undeploying);
	Check("undeploy: the disguise goes", !t.Unit.Disguised && t.Unit.RadarFlashes == flashes + 1);

	Ready(t);
	t.Unit.Deployed = true;
	t.Type.DeployingAnim = &t.Deploying;
	t.Unit.Undeploy();
	Check("undeploy: undeploying", t.Unit.Undeploying && t.Unit.Deployed);
	Check("undeploy: the animation, backwards", AnimClass::Array.Count == anims + 1 && t.Unit.DeployAnim != nullptr
		&& t.Unit.DeployAnim->Type == &t.Deploying && t.Unit.DeployAnim->Reverse && t.Unit.DeployAnim->LightConvert == Palette);
	CheckIs("undeploy: body animation from Start", t.Unit.Animation.Value, 2);

	// End + Start - 2 = 6 finishes it.
	t.Unit.Animation.Value = 5;
	t.Unit.Undeploy();
	Check("undeploy: frame 5: still undeploying", t.Unit.Undeploying && t.Unit.Deployed
		&& AnimClass::Array.Count == anims + 1);
	t.Unit.Animation.Value = 6;
	t.Unit.Undeploy();
	Check("undeploy: frame 6: done", !t.Unit.Undeploying && !t.Unit.Deployed);
	CheckIs("undeploy: no DeployToLand, no destination", t.Unit.DestinationsSet, 0);

	// DeployToLand: off to the nearest free cell, its own here.
	t.Unit.Deployed = true;
	t.Unit.Undeploying = true;
	t.Type.DeployToLand = true;
	t.Unit.Undeploy();
	Check("undeploy: DeployToLand: a destination", t.Unit.DestinationsSet == 1
		&& t.Unit.LastDestinationSet == &world->At(5, 5));
	Forget(t, anims, destroyed);
}

void TestGotoClearSpot(Things & t)
{
	Placement p;
	t.Yard.Asked = &p;
	// Where the unit goes (FootClass::GetDestination): the motor's
	// heading, (7, 6); `going` counts the questions.
	int & going = t.Loco.HeadAsked;
	auto heading = [&t]() {
		t.Loco.HeadScripted = true;
		t.Loco.Heading = Centre(7, 6);
	};

	Ready(t);
	heading();
	Check("clear spot: nothing to deploy into: true", t.Unit.GotoClearSpot());
	Check("clear spot: nothing asked, not marked", p.Asked == 0 && t.Unit.Marks == 0);

	// Room where it stands: the building's corner one cell up and left.
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	p = Placement{};
	p.Accept = CellStruct{4, 4};
	Check("clear spot: room here: true", t.Unit.GotoClearSpot());
	Check("clear spot: asked once, at (4, 4), for no house", p.Asked == 1 && p.Last.X == 4 && p.Last.Y == 4
		&& p.Self == &t.Yard && p.Owner == nullptr);
	Check("clear spot: lifted and put back", t.Unit.Marks == 2 && t.Unit.LastMark == MarkType::Down);
	CheckIs("clear spot: no destination", t.Unit.DestinationsSet, 0);

	// The third spot of the spiral, (5 + 1, 5 - 2), tried at (5, 2). (A
	// human's unit: the fake's SetDestination keeps no destination, so a
	// computer's would scatter after it.)
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	t.House.IsHumanPlayer = true;
	p = Placement{};
	p.Accept = CellStruct{5, 2};
	Check("clear spot: a spot found: false", !t.Unit.GotoClearSpot());
	CheckIs("clear spot: here, then three steps", p.Asked, 4);
	Check("clear spot: heading for (6, 3)", t.Unit.DestinationsSet == 1 && t.Unit.LastDestinationSet == &world->At(6, 3));
	CheckIs("clear spot: no scatter", going, 0);

	// No room anywhere, a human's unit: it stays.
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	t.House.IsHumanPlayer = true;
	going = 0;
	p = Placement{};
	Check("clear spot: no room: false", !t.Unit.GotoClearSpot());
	CheckIs("clear spot: here and the 36 spiral steps", p.Asked, 37);
	Check("clear spot: last asked (9 - 1, 5 - 1)", p.Last.X == 8 && p.Last.Y == 4);
	Check("clear spot: a human's unit stays", t.Unit.DestinationsSet == 0 && going == 0);

	// The computer's unit scatters anywhere: to where it is going, (7, 6).
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	going = 0;
	p = Placement{};
	Check("clear spot: computer, no room: false", !t.Unit.GotoClearSpot());
	CheckIs("clear spot: scatter asked where it goes", going, 1);
	Check("clear spot: scattered to (7, 6)", t.Unit.DestinationsSet == 1 && t.Unit.LastDestinationSet == &world->At(7, 6));
	going = 0;

	// A destination already: no search, no scatter.
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	t.Unit.Destination = &world->At(9, 9);
	p = Placement{};
	Check("clear spot: on its way: false", !t.Unit.GotoClearSpot());
	Check("clear spot: on its way: nothing asked", p.Asked == 0 && going == 0 && t.Unit.DestinationsSet == 0);
	Check("clear spot: on its way: still marked", t.Unit.Marks == 2);
	t.Unit.Destination = nullptr;

	// A construction yard of a house without the shipyard flag: the same
	// search.
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	BuildingTypeClass * yards[1] = {&t.Yard};
	{
		LentArray<BuildingTypeClass *> lent(world->Rules.BuildConst, yards, 1);
		p = Placement{};
		p.Accept = CellStruct{4, 4};
		Check("clear spot: a BuildConst, no flag: room here", t.Unit.GotoClearSpot() && p.Asked == 1);
	}

	// The house flagged for a shipyard (HouseClass::ShipYardConst_1F1): the
	// two searches for a place near water instead of the yard's own
	// placement (MapClass::NearByLocation, verified elsewhere), and the
	// flag clears.
	Ready(t);
	heading();
	t.Type.DeploysInto = &t.Yard;
	{
		HouseTypeClass country;
		t.House.Type = &country;
		BuildingTypeClass shipyard;
		for (BuildingTypeClass * type : {static_cast<BuildingTypeClass *>(&t.Yard), &shipyard}) {
			// Buildable by any house (HouseClass::FirstBuildableFromArray).
			type->OwnerFlags = 0xFFFFFFFFu;
			type->RequiredHouses = 0xFFFFFFFFu;
			type->ForbiddenHouses = 0xFFFFFFFFu;
			type->AIBasePlanningSide = -1;
		}
		BuildingTypeClass * shipyards[1] = {&shipyard};
		LentArray<BuildingTypeClass *> lentYards(world->Rules.BuildConst, yards, 1);
		LentArray<BuildingTypeClass *> lentShipyards(world->Rules.Shipyard, shipyards, 1);
		t.House.ShipYardConst_1F1 = true;
		p = Placement{};
		p.Accept = CellStruct{4, 4};
		Check("clear spot: a BuildConst, shipyard flag: no placement asked", !t.Unit.GotoClearSpot() && p.Asked == 0);
		Check("clear spot: the shipyard flag cleared", !t.House.ShipYardConst_1F1);
		t.House.ShipYardConst_1F1 = true;
		t.Unit.Destination = &world->At(9, 9);
		Check("clear spot: shipyard flag, on its way: kept", !t.Unit.GotoClearSpot() && t.House.ShipYardConst_1F1);
		t.House.ShipYardConst_1F1 = false;
		t.Unit.Destination = nullptr;
		t.Yard.OwnerFlags = 0;
		t.Yard.RequiredHouses = 0;
		t.Yard.ForbiddenHouses = 0;
		t.Yard.AIBasePlanningSide = 0;
		t.House.Type = nullptr;
	}
	t.Type.DeploysInto = nullptr;
}

struct Scattered
{
	bool Moved;
	CellClass * Cell;
};

// What a scatter did: a destination and the move mission, or neither.
Scattered Outcome(Things & t)
{
	bool const moved = t.Unit.DestinationsSet == 1 && t.Unit.QueuedMission == Mission::Move;
	return Scattered{moved, static_cast<CellClass *>(t.Unit.LastDestinationSet)};
}

bool Stayed(Things & t)
{
	return t.Unit.DestinationsSet == 0 && t.Unit.QueuedMission == Mission::None;
}

CellClass * Neighbour(int direction)
{
	CellStruct const & step = Unsorted::AdjacentCell[direction & 7];
	return &world->At(5 + step.X, 5 + step.Y);
}

void TestScatter(Things & t)
{
	// Where the unit goes (FootClass::GetDestination): the motor's
	// heading, unscripted the unit's own place (5, 5); `going` counts the
	// questions.
	int & going = t.Loco.HeadAsked;
	CoordStruct const west = Centre(4, 5);

	// Away from (4, 5): east (0x3FFF; ((3 + 1) >> 1) = 2), give or take
	// an eighth.
	Ready(t);
	Randomizer copy = world->Scenario.Random;
	int start = (copy.RandomRanged(0, 2) + 2 - 1) & 7;
	t.Unit.UnitClass::Scatter(west, false, false);
	Scattered s = Outcome(t);
	Check("scatter: away from the point", s.Moved && s.Cell == Neighbour(start));
	Check("scatter: one cell asked, toward it", t.Unit.OccupiedAsked == 1 && t.Unit.LastOccupiedFacing == start
		&& t.Unit.LastOccupiedCell == Neighbour(start) && t.Unit.LastOccupiedSource == nullptr && t.Unit.LastOccupiedAlt);
	// Twice by the scatter, once by IsOnBridge (slot 47: ObjectClass::
	// IsOnBridge asks where the unit goes).
	CheckIs("scatter: where it goes asked three times", going, 3);
	Check("scatter: draws as predicted", world->Scenario.Random.Random() == copy.Random());

	// No locomotor: a COM error in the executable (FIX
	// UnitScatterNoLocomotor).
	if constexpr (Fixes::Enabled) {
		Ready(t);
		t.Unit.Locomotor = nullptr;
		t.Unit.UnitClass::Scatter(west, false, false);
		Check("scatter: no locomotor: stays", Stayed(t));
	}

	Ready(t);
	t.Loco.Id = ClassID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	t.Unit.UnitClass::Scatter(west, false, false);
	Check("scatter: teleporting: stays", Stayed(t));

	Ready(t);
	t.Unit.CurrentMission = Mission::Sleep;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: asleep: stays", Stayed(t));

	Ready(t);
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	t.Unit.UnitClass::Scatter(west, false, false);
	Check("scatter: the mission forbids it: stays", Stayed(t));
	t.Unit.UnitClass::Scatter(west, true, false);
	Check("scatter: the mission ignored: goes", Outcome(t).Moved);

	Ready(t);
	t.Unit.PrimaryFacing.SetDesired(Dir(0x4000));
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: turning: stays", Stayed(t));

	Ready(t);
	t.Unit.Destination = &world->At(9, 9);
	t.Unit.UnitClass::Scatter(west, false, false);
	Check("scatter: on its way: stays", Stayed(t));
	t.Unit.UnitClass::Scatter(west, false, true);
	Check("scatter: on its way, destination ignored: goes", Outcome(t).Moved);
	Ready(t);
	t.Unit.Destination = &world->At(9, 9);
	t.Unit.unknown_bool_6AF = true;
	t.Unit.UnitClass::Scatter(west, false, true);
	Check("scatter: on its way, flag at +0x6AF: stays", Stayed(t));

	Ready(t);
	t.Unit.Deployed = true;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: deployed: stays", Stayed(t));
	Ready(t);
	t.Unit.Undeploying = true;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: undeploying: stays", Stayed(t));

	Ready(t);
	t.Loco.Powered = false;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: not powered: stays", Stayed(t));

	Ready(t);
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Paralyzed = true;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: a paralyzed mission: stays", Stayed(t));
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Paralyzed = false;

	Ready(t);
	t.Unit.Unloading = true;
	t.Unit.UnitClass::Scatter(west, true, true);
	Check("scatter: unloading: stays", Stayed(t));

	// With a target, one time in four (RandomRanged(1, 4) == 1).
	bool sawStay = false;
	bool sawGo = false;
	for (int tries = 0; tries < 40 && !(sawStay && sawGo); ++tries) {
		Ready(t);
		t.Unit.Target = &world->At(9, 9);
		copy = world->Scenario.Random;
		bool const goes = copy.RandomRanged(1, 4) == 1;
		int const first = goes ? (copy.RandomRanged(0, 2) + 1) & 7 : -1;
		t.Unit.UnitClass::Scatter(west, false, true);
		if (goes) {
			sawGo = true;
			Scattered const r = Outcome(t);
			Check("scatter: with a target, drawn 1: goes", r.Moved && r.Cell == Neighbour(first));
		} else {
			sawStay = true;
			Check("scatter: with a target, drawn 2-4: stays", Stayed(t));
		}
	}
	Check("scatter: both draws seen", sawStay && sawGo);
	t.Unit.Target = nullptr;

	// Every neighbour taken: it stays; all eight were asked.
	Ready(t);
	t.Unit.Occupied = 1;
	t.Unit.UnitClass::Scatter(west, false, false);
	Check("scatter: hemmed in: stays", Stayed(t));
	CheckIs("scatter: hemmed in: eight asked", t.Unit.OccupiedAsked, 8);

	// Bridge heads (flag 0x100) are passed over, but the first free one
	// is the fallback.
	Ready(t);
	for (int d = 0; d < 8; ++d) {
		Neighbour(d)->Flags |= 0x100u;
	}
	copy = world->Scenario.Random;
	start = (copy.RandomRanged(0, 2) + 1) & 7;
	t.Unit.UnitClass::Scatter(west, false, false);
	s = Outcome(t);
	Check("scatter: only bridge heads: the first free one", s.Moved && s.Cell == Neighbour(start));
	CheckIs("scatter: only bridge heads: all asked", t.Unit.OccupiedAsked, 8);
	Ready(t);
	copy = world->Scenario.Random;
	start = (copy.RandomRanged(0, 2) + 1) & 7;
	Neighbour(start)->Flags |= 0x100u;
	t.Unit.UnitClass::Scatter(west, false, false);
	s = Outcome(t);
	Check("scatter: a bridge head first: the next one", s.Moved && s.Cell == Neighbour(start + 1));

	// Scatter anywhere (the zero position): the nearest free cell around
	// where it goes, (7, 6) itself; no mission queued.
	Ready(t);
	t.Loco.HeadScripted = true;
	t.Loco.Heading = Centre(7, 6);
	CoordStruct const nowhere{0, 0, 0};
	t.Unit.UnitClass::Scatter(nowhere, false, false);
	Check("scatter anywhere: to (7, 6)", t.Unit.DestinationsSet == 1 && t.Unit.LastDestinationSet == &world->At(7, 6));
	Check("scatter anywhere: no mission queued", t.Unit.QueuedMission == Mission::None);
	CheckIs("scatter anywhere: where it goes asked once", going, 1);
	CheckIs("scatter anywhere: no cell asked", t.Unit.OccupiedAsked, 0);
	world->Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	scheme = new ColorScheme(); // appends itself to ColorScheme::Array
	scheme->LightConvert = Palette;
	Things * const things = new Things;
	TestDeploy(*things);
	TestUndeploy(*things);
	TestGotoClearSpot(*things);
	TestScatter(*things);
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	scheme->LightConvert = nullptr; // a stand-in: not the scheme's to free
	delete scheme;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
