// The infantry locomotor's step, orders and arrival question (wave 12b,
// middle range).
// VERIFIES 0x75AC80 (WalkLocomotionClass::Process)
// VERIFIES 0x75ACB0 (WalkLocomotionClass::Move_To)
// VERIFIES 0x75AE30 (WalkLocomotionClass::Force_Immediate_Destination)
// VERIFIES 0x75CA80 (WalkLocomotionClass::Is_Moving_Here)
//
// Expected values by hand from the disassembly. The walk step
// (Movement_AI 0x75AEC0, converted in wave 13b and verified in
// w13m_walkstep) runs: Process is checked by its effect on a walker with
// nowhere to go (its speed set to 0 while InProcessing is set); the
// head-to step (Set_Head_To_Coord 0x75C240, converted in wave 13b) runs. A level is 104 leptons here (the game computes its
// copies at startup); the height of 60 pixels is (60 - 0.5) * 2 = 119 with
// the factor set to 2.
#include "locomotion/walklocomotionclass.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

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

// A map of null cells; Put installs one.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// A walker that counts its slot 339 (the stop it is told of) and records
// its occupation marks (slot 60).
class Walker : public FakeUnit
{
public:
	void vt_entry_54C() override { ++Stops; }
	// Slot 337: the speeds set and whether the locomotor was processing.
	void SetSpeedPercentage(double percentage) override
	{
		++SpeedsSet;
		SawProcessing = Loco != nullptr && Loco->InProcessing;
		FootClass::SetSpeedPercentage(percentage);
	}
	WalkLocomotionClass const * Loco = nullptr;
	int SpeedsSet = 0;
	bool SawProcessing = false;
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Marks;
		LastMarked = coords;
	}
	int Stops = 0;
	int Marks = 0;
	CoordStruct LastMarked{};
};

struct Linked
{
	Linked()
	{
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	TechnoArrayGuard Guard;
	Walker Unit;
	WalkLocomotionClass Loco;
};

// --- 0x75AC80 ---------------------------------------------------------------

void TestProcess()
{
	Linked linked;
	WalkLocomotionClass & loco = linked.Loco;
	Walker & unit = linked.Unit;
	unit.Loco = &loco;
	// Heading nowhere with nowhere to go: the step sets a speed above 0 to
	// 0 (while processing) and changes nothing else; the answer is the
	// moving flag.
	unit.SpeedPercentage = 0.5;
	loco.IsMoving = true;
	Check("process: moving after the step", loco.Process() && unit.SpeedsSet == 1 && unit.SawProcessing
		&& unit.SpeedPercentage == 0.0 && !loco.InProcessing);
	unit.SawProcessing = false;
	loco.IsMoving = false;
	Check("process: at rest after the step (speed 0 left alone)", !loco.Process() && unit.SpeedsSet == 1 && !loco.InProcessing);
	unit.Loco = nullptr;
}

// --- 0x75ACB0 ---------------------------------------------------------------

void TestMoveTo()
{
	Linked linked;
	WalkLocomotionClass & loco = linked.Loco;
	Walker & unit = linked.Unit;
	Board board;
	double const savedFactor = TacticalClass::PixelToHeightFactor;
	TacticalClass::PixelToHeightFactor = 2.0;
	board.Put(19, 23);
	board.Put(30, 31).Flags = 0x100;
	CoordStruct const plain{19 * 256 + 5, 23 * 256 + 9, 40};
	CoordStruct const bridge{30 * 256 + 5, 31 * 256 + 9, 40};

	loco.Move_To(plain);
	Check("move: the destination, moving", Same(loco.MovingDestination, plain) && loco.IsMoving);
	loco.IsMoving = false;
	loco.Move_To(bridge);
	Check("move: onto a bridge head, 60 pixels up", loco.MovingDestination.X == bridge.X && loco.MovingDestination.Z == 40 + 119
		&& loco.IsMoving);

	// The zero coordinate while heading for a cell: the destination goes,
	// the walker keeps moving.
	loco.HeadToCoord = CoordStruct{1, 1, 1};
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("move: zero while heading somewhere", Same(loco.MovingDestination, CoordStruct{0, 0, 0}) && loco.IsMoving
		&& unit.Stops == 0);
	// Heading nowhere: it stops, and the walker hears of it once.
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("move: zero, heading nowhere: stopped", !loco.IsMoving && unit.Stops == 1);
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("move: already stopped, not told again", !loco.IsMoving && unit.Stops == 1);

	// Refused: under EMP, being warped out or in; paralysis is not asked.
	auto refused = [&](char const * what) {
		loco.MovingDestination = CoordStruct{1, 2, 3};
		loco.IsMoving = false;
		loco.Move_To(plain);
		Check(what, Same(loco.MovingDestination, CoordStruct{1, 2, 3}) && !loco.IsMoving);
	};
	unit.EMPLockRemaining = 5;
	refused("move: under EMP");
	unit.EMPLockRemaining = 0;
	unit.BeingWarpedOut = true;
	refused("move: being warped out");
	unit.BeingWarpedOut = false;
	unit.WarpingOut = true;
	refused("move: warping in");
	unit.WarpingOut = false;
	Unsorted::CurrentFrame = 950;
	unit.ParalysisTimer.StartTime = 950;
	unit.ParalysisTimer.TimeLeft = 100;
	loco.Move_To(plain);
	Check("move: a paralyzed walker is still ordered", Same(loco.MovingDestination, plain) && loco.IsMoving);
	unit.ParalysisTimer.TimeLeft = 0;
	TacticalClass::PixelToHeightFactor = savedFactor;
}

// --- 0x75AE30 ---------------------------------------------------------------

void TestForce()
{
	Linked linked;
	WalkLocomotionClass & loco = linked.Loco;
	Walker & unit = linked.Unit;
	// Set_Head_To_Coord (0x75C240) is converted (wave 13b; the cell it
	// heads for is verified in w13m_walk_test): the zero coordinate heads
	// nowhere, the occupation lifted where it headed and marked where the
	// walker stands.
	CoordStruct const zero{0, 0, 0};
	unit.Location = CoordStruct{3 * 256 + 1, 4 * 256 + 2, 0};
	// Heading nowhere now, a destination left: still moving.
	loco.IsMoving = true;
	loco.HeadToCoord = CoordStruct{700, 800, 0};
	loco.MovingDestination = CoordStruct{9, 9, 9};
	loco.Force_Immediate_Destination(zero);
	Check("force: a destination left", loco.IsMoving && unit.Stops == 0 && Same(loco.HeadToCoord, zero));
	Check("force: lifted where it headed, marked where it stands", unit.Unmarks == 1
		&& Same(unit.LastUnmarked, CoordStruct{700, 800, 0}) && unit.Marks == 1 && Same(unit.LastMarked, unit.Location));
	// Nothing left: stopped, the walker told.
	loco.MovingDestination = zero;
	loco.Force_Immediate_Destination(zero);
	Check("force: nothing left, stopped", !loco.IsMoving && unit.Stops == 1);
	Check("force: lifted and marked where it stands", unit.Unmarks == 2 && Same(unit.LastUnmarked, unit.Location)
		&& unit.Marks == 2);
	// At rest before: not told.
	loco.Force_Immediate_Destination(zero);
	Check("force: at rest before, not told", !loco.IsMoving && unit.Stops == 1);
}

// --- 0x75CA80 ---------------------------------------------------------------

void TestMovingHere()
{
	Linked linked;
	WalkLocomotionClass & loco = linked.Loco;
	int & level = InitialValues::g_b45c28;
	int const savedLevel = level;
	level = 104;
	loco.HeadToCoord = CoordStruct{5 * 256 + 10, 7 * 256 + 200, 300};
	Check("here: the same cell, the same height", loco.Is_Moving_Here(CoordStruct{5 * 256 + 255, 7 * 256, 300}));
	Check("here: a level apart", loco.Is_Moving_Here(CoordStruct{5 * 256, 7 * 256, 300 - 104}));
	Check("here: more than a level apart", !loco.Is_Moving_Here(CoordStruct{5 * 256, 7 * 256, 300 + 105}));
	Check("here: another cell", !loco.Is_Moving_Here(CoordStruct{6 * 256, 7 * 256, 300}));
	// Leptons -1 .. -255 are cell 0 (toward zero), like 0 .. 255.
	loco.HeadToCoord = CoordStruct{-100, 50, 0};
	Check("here: cell 0 from both sides", loco.Is_Moving_Here(CoordStruct{100, -50, 0}));
	// Heading nowhere: the linked object's place.
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	linked.Unit.Location = CoordStruct{3 * 256 + 1, 4 * 256 + 2, 0};
	Check("here: the object's place", loco.Is_Moving_Here(CoordStruct{3 * 256 + 100, 4 * 256 + 100, 50}));
	level = savedLevel;
}

} // namespace

int main()
{
	TestProcess();
	TestMoveTo();
	TestForce();
	TestMovingHere();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
