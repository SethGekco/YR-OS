// VERIFIES 0x4C91E0 (FacingClass::FacingClass(int))
// VERIFIES 0x4C9300 (FacingClass::SetCurrent)
// VERIFIES 0x426630 (CDTimerClass::GetTimeLeft)
// VERIFIES 0x513C20 (HoverLocomotionClass::HoverLocomotionClass)
// VERIFIES 0x513CB0 (HoverLocomotionClass::Link_To_Object, slot 3)
// VERIFIES 0x6D2120 (TacticalClass::HeightFromPixels, named by behavior)
// VERIFIES 0x5B0080 (MechLocomotionClass::Move_To, slot 17)
// The facing a locomotor builds, the hover locomotor's start and link, and
// the walker's Move_To. Expected values are worked out by hand from the
// disassembly. FakeMech answers Move_To with a recorder, so the body is
// called by its qualified name.
#include "fakes.h"

#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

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

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

void TestFacing()
{
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	FacingClass const ten(10);
	CheckIs("facing: looks north", ten.DesiredFacing.Raw, 0);
	CheckIs("facing: started north", ten.StartFacing.Raw, 0);
	CheckIs("facing: timer stamped with the frame", ten.RotationTimer.StartTime, 500);
	CheckIs("facing: nothing left on the timer", ten.RotationTimer.TimeLeft, 0);
	CheckIs("facing: rate 10 is 0x0A00", ten.ROT.Raw, 0x0A00);
	CheckIs("facing: rate 0", FacingClass(0).ROT.Raw, 0);
	CheckIs("facing: rate 126", FacingClass(126).ROT.Raw, 0x7E00);
	CheckIs("facing: rate 127", FacingClass(127).ROT.Raw, 0x7F00);
	CheckIs("facing: rate 128 is 127", FacingClass(128).ROT.Raw, 0x7F00);
	CheckIs("facing: rate 1000 is 127", FacingClass(1000).ROT.Raw, 0x7F00);
	// A negative rate is not capped: its low byte goes in.
	CheckIs("facing: rate -1", FacingClass(-1).ROT.Raw, 0xFF00);
	CheckIs("facing: rate -256", FacingClass(-256).ROT.Raw, 0);
	Unsorted::CurrentFrame = frame;
}

void TestTimerAndSetCurrent()
{
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	CDTimerClass timer;
	timer.StartTime = -1;
	timer.TimeLeft = 7;
	CheckIs("timer: never started, as it is", timer.GetTimeLeft(), 7);
	timer.TimeLeft = -3;
	CheckIs("timer: never started, negative", timer.GetTimeLeft(), -3);
	timer.StartTime = 990;
	timer.TimeLeft = 25;
	CheckIs("timer: 10 of 25 frames gone", timer.GetTimeLeft(), 15);
	timer.TimeLeft = 10;
	CheckIs("timer: just run out", timer.GetTimeLeft(), 0);
	timer.TimeLeft = 4;
	CheckIs("timer: long run out", timer.GetTimeLeft(), 0);
	timer.TimeLeft = 11;
	CheckIs("timer: one frame left", timer.GetTimeLeft(), 1);

	// A facing at rest: Current is the target.
	FacingClass facing(16); // ROT 0x1000
	facing.DesiredFacing.Raw = 0x4000;
	facing.StartFacing.Raw = 0x4000;
	DirStruct const same{0x4000, 0};
	DirStruct const other{0x8000, 0x1234};
	facing.RotationTimer.StartTime = 5;
	Check("set current: already there", !facing.SetCurrent(same));
	CheckIs("set current: the timer is restarted all the same", facing.RotationTimer.StartTime, 1000);
	CheckIs("set current: nothing left", facing.RotationTimer.TimeLeft, 0);
	Unsorted::CurrentFrame = 1010;
	Check("set current: elsewhere", facing.SetCurrent(other));
	Check("set current: target and start", facing.DesiredFacing.Raw == 0x8000 && facing.StartFacing.Raw == 0x8000);
	CheckIs("set current: the padding word comes along", facing.DesiredFacing.Padding, 0x1234);
	CheckIs("set current: timer restarted", facing.RotationTimer.StartTime, 1010);

	// In mid-turn: from 0 to 0x4000 at 0x1000 a frame is 4 steps of
	// 0x1000; with 3 frames left the facing is 0x4000 - 3 * 0x1000.
	facing.StartFacing.Raw = 0;
	facing.DesiredFacing.Raw = 0x4000;
	facing.RotationTimer.StartTime = 1009;
	facing.RotationTimer.TimeLeft = 4;
	DirStruct const mid{0x1000, 0};
	Check("set current: the facing in mid-turn is not new", !facing.SetCurrent(mid));
	Check("set current: target and start are left alone", facing.DesiredFacing.Raw == 0x4000 && facing.StartFacing.Raw == 0);
	// The timer is cleared, though: the turn is over, at its target.
	CheckIs("set current: the turn is ended", facing.RotationTimer.TimeLeft, 0);
	CheckIs("set current: at the target", facing.Current().Raw, 0x4000);
	facing.StartFacing.Raw = 0;
	facing.RotationTimer.StartTime = 1009;
	facing.RotationTimer.TimeLeft = 4;
	Check("set current: the target itself is new in mid-turn", facing.SetCurrent(DirStruct{0x4000, 0}));
	Check("set current: both set", facing.DesiredFacing.Raw == 0x4000 && facing.StartFacing.Raw == 0x4000);
	// A facing that does not turn (ROT 0) is always at its target.
	FacingClass still(0);
	still.DesiredFacing.Raw = 0x2000;
	still.StartFacing.Raw = 0;
	still.RotationTimer.StartTime = 1010;
	still.RotationTimer.TimeLeft = 50;
	Check("set current: no rate, the target is not new", !still.SetCurrent(DirStruct{0x2000, 0}));
	Check("set current: no rate, the start is", still.SetCurrent(DirStruct{0, 0}));
	Unsorted::CurrentFrame = frame;
}

void TestHover()
{
	TechnoArrayGuard guard;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 600;
	FakeHover hover;
	Check("hover: no destination", hover.MovingDestination.X == 0 && hover.MovingDestination.Y == 0 && hover.MovingDestination.Z == 0);
	Check("hover: no heading", hover.HeadToCoord.X == 0 && hover.HeadToCoord.Y == 0 && hover.HeadToCoord.Z == 0);
	CheckIs("hover: a facing that does not turn", hover.LocomotionFacing.ROT.Raw, 0);
	CheckIs("hover: stamped with the frame", hover.LocomotionFacing.RotationTimer.StartTime, 600);
	CheckIs("hover: nothing left on its timer", hover.LocomotionFacing.RotationTimer.TimeLeft, 0);
	Check("hover: speeds", hover.MaxSpeed == 0.0 && hover.CurrentSpeed == 0.0 && hover.BoostSpeed == 1.0 && hover.CurrentWobbles == 0.0);
	Check("hover: no kick", !hover.unknown_bool_68 && hover.unknown_int_6C == 0 && !hover.unknown_bool_70);
	Check("hover: linked to nothing", hover.LinkedTo == nullptr && hover.Owner == nullptr);

	// Link: the base's link, then a fresh facing at twice the type's ROT.
	static UnitTypeClass type;
	static FakeFoot foot;
	foot.TypePtr = &type;
	type.ROT = 5;
	hover.LocomotionFacing.DesiredFacing.Raw = 0x4000;
	hover.LocomotionFacing.StartFacing.Raw = 0x2000;
	hover.LocomotionFacing.RotationTimer.TimeLeft = 9;
	Unsorted::CurrentFrame = 640;
	CheckIs("link: answers S_OK", hover.Link_To_Object(&foot), 0);
	Check("link: linked", hover.LinkedTo == &foot && hover.Owner == &foot);
	CheckIs("link: twice the ROT", hover.LocomotionFacing.ROT.Raw, 0x0A00);
	CheckIs("link: looks north again", hover.LocomotionFacing.DesiredFacing.Raw, 0);
	CheckIs("link: started north", hover.LocomotionFacing.StartFacing.Raw, 0);
	CheckIs("link: timer stamped anew", hover.LocomotionFacing.RotationTimer.StartTime, 640);
	CheckIs("link: nothing left", hover.LocomotionFacing.RotationTimer.TimeLeft, 0);
	type.ROT = 63;
	hover.Link_To_Object(&foot);
	CheckIs("link: ROT 63 turns at 126", hover.LocomotionFacing.ROT.Raw, 0x7E00);
	type.ROT = 64;
	hover.Link_To_Object(&foot);
	CheckIs("link: ROT 64 turns at 127", hover.LocomotionFacing.ROT.Raw, 0x7F00);
	type.ROT = 0;
	Unsorted::CurrentFrame = frame;
}

void TestHeightFromPixels()
{
	double const saved = TacticalClass::PixelToHeightFactor;
	TacticalClass::PixelToHeightFactor = 4.0;
	CheckIs("pixels: (60 - 0.5) * 4", TacticalClass::HeightFromPixels(60), 238);
	CheckIs("pixels: (0 - 0.5) * 4", TacticalClass::HeightFromPixels(0), -2);
	CheckIs("pixels: (1 - 0.5) * 4", TacticalClass::HeightFromPixels(1), 2);
	TacticalClass::PixelToHeightFactor = 0.25;
	// 9.5 * 0.25 = 2.375, cut to 2; -0.5 * 0.25 is cut to 0.
	CheckIs("pixels: cut toward zero", TacticalClass::HeightFromPixels(10), 2);
	CheckIs("pixels: cut toward zero from below", TacticalClass::HeightFromPixels(0), 0);
	CheckIs("pixels: negative", TacticalClass::HeightFromPixels(-9), -2);
	TacticalClass::PixelToHeightFactor = saved;
}

void TestMechMove()
{
	static World world;
	TechnoArrayGuard guard;
	std::vector<CellClass *> cells(0x40000, nullptr);
	static CellClass plain;
	static CellClass bridge;
	plain.MapCoords = CellStruct{10, 10};
	bridge.MapCoords = CellStruct{12, 10};
	bridge.Flags = 0x100;
	cells[10 * 0x200 + 10] = &plain;
	cells[10 * 0x200 + 12] = &bridge;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	double const saved = TacticalClass::PixelToHeightFactor;
	TacticalClass::PixelToHeightFactor = 4.0; // 60 pixels are 238 leptons
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 700;

	static FakeFoot walker;
	FakeMech mech;
	mech.LinkedTo = &walker;
	mech.Owner = &walker;
	CoordStruct const there{10 * 256 + 40, 10 * 256 + 200, 7};
	mech.MechLocomotionClass::Move_To(there);
	Check("move: the destination", mech.MovingDestination.X == there.X && mech.MovingDestination.Y == there.Y && mech.MovingDestination.Z == 7);
	Check("move: moving", mech.IsMoving);
	CheckIs("move: the recorder was not asked", mech.Moves, 0);

	// A bridge head: raised by the height of 60 pixels.
	CoordStruct const onBridge{12 * 256 + 128, 10 * 256 + 128, 7};
	mech.IsMoving = false;
	mech.MechLocomotionClass::Move_To(onBridge);
	CheckIs("move: onto a bridge head, raised", mech.MovingDestination.Z, 7 + 238);
	Check("move: onto a bridge head, the rest", mech.MovingDestination.X == onBridge.X && mech.MovingDestination.Y == onBridge.Y && mech.IsMoving);

	// Four states of the linked object in which nothing happens.
	auto refused = [&](char const * what) {
		mech.IsMoving = false;
		mech.MovingDestination = CoordStruct{1, 2, 3};
		mech.MechLocomotionClass::Move_To(there);
		Check(what, !mech.IsMoving && mech.MovingDestination.X == 1 && mech.MovingDestination.Y == 2 && mech.MovingDestination.Z == 3);
	};
	walker.EMPLockRemaining = 5;
	refused("move: under EMP");
	walker.EMPLockRemaining = 0;
	walker.ParalysisTimer.StartTime = 700;
	walker.ParalysisTimer.TimeLeft = 10;
	refused("move: paralyzed");
	walker.ParalysisTimer.TimeLeft = 0;
	walker.BeingWarpedOut = true;
	refused("move: being warped out");
	walker.BeingWarpedOut = false;
	walker.WarpingOut = true;
	refused("move: warping in");
	walker.WarpingOut = false;
	mech.MechLocomotionClass::Move_To(there);
	Check("move: free again", mech.IsMoving && mech.MovingDestination.X == there.X);

	Unsorted::CurrentFrame = frame;
	TacticalClass::PixelToHeightFactor = saved;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
}

} // namespace

int main()
{
	TestFacing();
	TestTimerAndSetCurrent();
	TestHover();
	TestHeightFromPixels();
	TestMechMove();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
