// VERIFIES 0x5B0060
// VERIFIES 0x5B17B0
// VERIFIES 0x718100
// VERIFIES 0x719BF0
// VERIFIES 0x514D90
// The walker's step and head-to cell, the chrono locomotor's move order and
// its warp timer, the hovercraft's move order (wave 13a), on the wave 10a
// ground. Expected values by hand from the disassembly; the walk step
// (0x5B01C0), the warp search (0x718B70), the crate pick-up (0x481A00), the
// target search (0x709480) and the hovercraft's path step and next cell
// (0x5164D0, 0x514F70) are pending calls the test answers.
#include "w13f_common.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "runtime/pending.h"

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
	int MarksSet = 0;
	CoordStruct LastMarked{};
	bool Paralyzed = false;
};

struct Walker : ConcreteLocomotion<MechLocomotionClass>
{
	long Load(IStream *) override { return 0; }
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
	// Process: the walk step with true, then whether moving.
	std::vector<bool> steps;
	Pending::Handler step(0x5B01C0, [&](MechLocomotionClass * self, bool unknown) {
		Check("process: the step on the locomotor", self == &loco);
		steps.push_back(unknown);
	});
	loco.IsMoving = true;
	Check("process: moving", loco.Process() && steps.size() == 1 && steps[0]);
	loco.IsMoving = false;
	Check("process: still", !loco.Process() && steps.size() == 2);

	// Set_Head_To_Coord.
	std::vector<CellClass *> crates;
	bool crateAnswer = true;
	Pending::Handler crate(0x481A00, [&](CellClass * cell, FootClass * who) {
		crates.push_back(cell);
		Check("head: the crate asked for the object", who == &foot);
		return crateAnswer;
	});
	int const ground = MapClass::Instance.GetZPos(Centre(6, 6));
	Check("head: a free cell", loco.Set_Head_To_Coord(Centre(6, 6)));
	Check("head: headed for, at the ground's height", Same(loco.HeadToCoord, Centre(6, 6, ground)));
	Check("head: its crate looked at", crates.size() == 1 && crates[0] == &world->At(6, 6));
	Check("head: marked there, nothing unmarked", foot.MarksSet == 1 && Same(foot.LastMarked, loco.HeadToCoord)
		&& foot.Unmarks == 0);
	// The next one: the old mark goes first.
	Check("head: the next cell", loco.Set_Head_To_Coord(Centre(7, 6)));
	Check("head: the old cell unmarked", foot.Unmarks == 1 && Same(foot.LastUnmarked, Centre(6, 6, ground))
		&& foot.MarksSet == 2 && Same(foot.LastMarked, Centre(7, 6, ground)));
	// Refused (no crate pick-up allowed): no cell, marked where it stands.
	crateAnswer = false;
	Check("head: refused", !loco.Set_Head_To_Coord(Centre(8, 6)));
	Check("head refused: no cell, marked where it is", Same(loco.HeadToCoord, CoordStruct{0, 0, 0})
		&& foot.Unmarks == 2 && foot.MarksSet == 3 && Same(foot.LastMarked, foot.Location));
	// Refused and dead: nothing marked.
	foot.IsAlive = false;
	Check("head: refused and dead", !loco.Set_Head_To_Coord(Centre(8, 6)) && foot.MarksSet == 3 && foot.Unmarks == 2);
	foot.IsAlive = true;
	// Allowed but in limbo: refused the same way.
	crateAnswer = true;
	foot.InLimbo = true;
	Check("head: in limbo", !loco.Set_Head_To_Coord(Centre(8, 6)) && foot.MarksSet == 4
		&& Same(loco.HeadToCoord, CoordStruct{0, 0, 0}));
	foot.InLimbo = false;
	// The zero coordinate: no height looked up; cell (0, 0) asked; the
	// zero coordinate as the cell: marked where it is, false.
	crates.clear();
	Check("head: the zero coordinate", !loco.Set_Head_To_Coord(CoordStruct{0, 0, 0}));
	Check("head zero: the cell (0, 0) asked, marked where it is", crates.size() == 1 && crates[0] == &world->At(0, 0)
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
	TeleportLocomotionClass loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	std::vector<CoordStruct> asked;
	CoordStruct found{0, 0, 0};
	Pending::Handler search(0x718B70, [&](TeleportLocomotionClass * self, CoordStruct const * to) {
		asked.push_back(*to);
		self->LastCoords = found;
		return true;
	});
	// Under EMP: the destination forgotten, nothing searched.
	foot.Destination = &world->At(9, 9);
	foot.EMPLockRemaining = 5;
	loco.Move_To(Centre(8, 8));
	Check("move: under EMP, the destination forgotten", foot.Destination == nullptr && asked.empty() && !loco.Moving
		&& foot.DestinationsSet == 0);
	foot.EMPLockRemaining = 0;
	// Nothing found: no destination (slot 288 with none).
	loco.Move_To(Centre(8, 8));
	Check("move: the search asked", asked.size() == 1 && Same(asked[0], Centre(8, 8)));
	Check("move: nothing found, no destination", !loco.Moving && foot.DestinationsSet == 1
		&& foot.LastDestinationSet == nullptr);
	// Found: moving there.
	found = Centre(9, 8, 40);
	loco.Move_To(Centre(9, 8));
	Check("move: found, moving there", loco.Moving && Same(loco.MovingDestination, found) && foot.DestinationsSet == 1);
	loco.Moving = false;
	loco.MovingDestination = CoordStruct{0, 0, 0};
	// An infantry being unlimboed: the cell's content scattered (an empty
	// cell: nothing to see), then the search.
	FakeInfantry soldier;
	Place(soldier, Centre(5, 6));
	soldier.UnlimboingInfantry = true;
	loco.Owner = &soldier;
	loco.LinkedTo = &soldier;
	asked.clear();
	loco.Move_To(Centre(7, 7));
	Check("move: an infantry, searched", asked.size() == 1 && loco.Moving);
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	loco.Moving = false;

	// The warp timer.
	std::vector<TechnoClass *> looked;
	bool lookAnswer = false;
	Pending::Handler look(0x709480, [&](TechnoClass * self) {
		looked.push_back(self);
		return lookAnswer;
	});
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
	Check("timer out: looked for a target, none, idle", looked.size() == 1 && looked[0] == &foot && foot.EnterIdles == 1
		&& !foot.LastEnterIdleInitial && foot.LastEnterIdleUnused);
	Check("timer out: the targeting timer hurried (4 to 8 frames)", foot.TargetingTimer.StartTime == 100
		&& foot.TargetingTimer.TimeLeft >= 4 && foot.TargetingTimer.TimeLeft <= 8);
	// Found one: not idle; state 0 stays.
	lookAnswer = true;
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
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
}

void TestHover()
{
	world->Reset();
	Walkee foot;
	Place(foot, Centre(5, 5));
	FakeHover loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	loco.Powered = true;
	std::vector<bool> steps;
	std::vector<bool> nexts;
	Pending::Handler step(0x5164D0, [&](HoverLocomotionClass * self, bool unknown) {
		Check("hover: the path step on the locomotor", self == &loco);
		steps.push_back(unknown);
	});
	Pending::Handler next(0x514F70, [&](HoverLocomotionClass * self, bool unknown) {
		Check("hover: the next cell on the locomotor", self == &loco);
		nexts.push_back(unknown);
		return true;
	});
	int const ground = MapClass::Instance.GetZPos(Centre(8, 8));
	// Paralyzed: only the destination taken (its height not looked up).
	foot.Paralyzed = true;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8, 77));
	Check("hover paralyzed: the destination as given, nothing else", Same(loco.MovingDestination, Centre(8, 8, 77))
		&& steps.empty() && nexts.empty());
	foot.Paralyzed = false;
	// Resting (MaxSpeed 0): full speed, a step, the next cell.
	foot.SpeedPercentage = 0.5;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8, 77));
	Check("hover resting: at the ground's height", Same(loco.MovingDestination, Centre(8, 8, ground)));
	Check("hover resting: full speed, the step (false), the next cell (true)", foot.SpeedPercentage == 1.0
		&& steps.size() == 1 && !steps[0] && nexts.size() == 1 && nexts[0] && loco.MaxSpeed == 0.0);
	// Over a bridge cell: the deck's height (four levels up).
	world->At(9, 8).Flags |= 0x100u;
	loco.HoverLocomotionClass::Move_To(Centre(9, 8));
	CheckIs("hover bridge: on the deck", loco.MovingDestination.Z,
		MapClass::Instance.GetZPos(Centre(9, 8)) + InitialValues::g_a8f1b4);
	world->At(9, 8).Flags &= ~0x100u;
	CheckIs("hover bridge: the deck is four levels", InitialValues::g_a8f1b4, 4 * InitialValues::g_a8f1c0);
	// The zero coordinate: taken, nothing more.
	steps.clear();
	nexts.clear();
	loco.HoverLocomotionClass::Move_To(CoordStruct{0, 0, 0});
	Check("hover zero: nothing more", steps.empty() && nexts.empty() && loco.MovingDestination.X == 0
		&& loco.MovingDestination.Y == 0);
	// No power (on the ground): nothing more.
	loco.Powered = false;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover unpowered: nothing more", steps.empty() && nexts.empty() && Same(loco.MovingDestination, Centre(8, 8, ground)));
	loco.Powered = true;
	// Moving with a cell to head to: nothing more.
	loco.MaxSpeed = 0.5;
	loco.HeadToCoord = Centre(6, 5, ground);
	foot.SpeedPercentage = 0.5;
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover moving, heading somewhere: nothing more", steps.empty() && nexts.empty() && loco.MaxSpeed == 0.5
		&& foot.SpeedPercentage == 0.5);
	// Moving, heading nowhere: MaxSpeed 1.0, then as resting.
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	loco.HoverLocomotionClass::Move_To(Centre(8, 8));
	Check("hover moving, heading nowhere: full speed, a step, the next cell", loco.MaxSpeed == 1.0
		&& foot.SpeedPercentage == 1.0 && steps.size() == 1 && !steps[0] && nexts.size() == 1 && nexts[0]);
	loco.MovingDestination = CoordStruct{0, 0, 0};
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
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
