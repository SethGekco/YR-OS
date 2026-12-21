// VERIFIES 0x515ED0
// VERIFIES 0x514310
// The hovercraft's steering (HoverLocomotionClass::Steer, named by
// behavior) and its frame (Process), wave 13b, middle range, on the wave
// 10a ground. Expected values by hand from the disassembly: where they are
// a converted callee's answer (the game's table atan2, sine, cosine and
// square root, Math::; the x87 chops, FPU::) the test asks that callee the
// same question in the order the disassembly does. [General] HoverBoost,
// HoverAcceleration and HoverBrake are read from the rules (+0x5D8,
// +0x5E0, +0x5E8; since wave 14b): the Rules constructor's (1.3, 0.03,
// 0.03), and one case with other values. HoverBob, HoverDampen and
// HoverHeight are zero on the test rules, so UpdateHeight keeps the
// height. The craft's speed (FootClass slot 334), height (slot 114), cell
// claims (slot 60), position updates (slot 99), Mark calls (slot 73),
// location sets (slot 109) and fall (slot 59) are scripted or recorded; the
// locomotor's Is_Moving and Is_Powered are scripted. The crate pick-up
// (CellClass::CollectCrate 0x481A00) is real since wave 14b: the crates of
// W14m::CrateProbe show it (taken, or refused with the cell noted) and its
// devices put the craft in a tunnel or kill it while a crate is taken.
#include "w12n_common.h"
#include "w14m_crateprobe.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/hoverlocomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "runtime/pending.h"

#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * house = nullptr;
UnitTypeClass * type = nullptr;
AnimTypeClass * wake = nullptr;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct const Zero{0, 0, 0};

// Process ends with UpdateHeight, which sets the height (and so Z) again:
// the steps are compared level.
bool LevelSame(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

// The Rules constructor's values (0x665650) the code falls back on.
double const Boost = 0x1.4cccccccccccdp+0;
double const Acceleration = 0x1.eb851eb851eb8p-6;
double const Brake = 0x1.eb851eb851eb8p-6;

// The facing from `from` to `to` as the disassembly works it out (0x5143A6
// and 0x515F34): table atan2 of (from.Y - to.Y, to.X - from.X), less pi /
// 2, times -65536 / (2 pi), truncated, cut to 16 bits.
unsigned short Toward(CoordStruct const & from, CoordStruct const & to)
{
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X));
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, 0x1.921fb54442d18p+0), -0x1.45f07af68ecefp+13)));
}

// One frame's step of `speed` leptons along `raw` (0x5147E6): the facing
// less 0x3FFF times -pi / 32767 (0x7E2810); Y less sine times speed, X
// plus cosine times speed, each truncated; Z kept.
CoordStruct Step(CoordStruct const & from, unsigned short raw, int speed)
{
	double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(raw) - 0x3FFF), -0x1.9222d989f5e57p-14);
	double const length = static_cast<double>(speed);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), length)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), length), static_cast<double>(from.X)));
	return CoordStruct{x, y, from.Z};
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

struct Craft : Vehicle
{
	int GetCurrentSpeed() const override { return Speed; }
	bool IsParalyzed() const override { return Paralyzed; }
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Claims;
		LastClaim = coords;
	}
	void UpdatePosition(int how) override
	{
		++Updates;
		LastUpdate = how;
		if (DieOnUpdate) {
			IsAlive = false;
		}
	}
	void DropAsBomb() override { ++Bombs; }
	bool Mark(MarkType mark) override
	{
		MarkLog.push_back(mark);
		return Vehicle::Mark(mark);
	}
	void SetLocation(CoordStruct const & coords) override
	{
		OnMapAtSet.push_back(IsOnMap);
		Vehicle::SetLocation(coords);
	}
	int Speed = 0;
	bool Paralyzed = false;
	int Claims = 0;
	CoordStruct LastClaim{};
	int Updates = 0;
	int LastUpdate = -1;
	bool DieOnUpdate = false;
	int Bombs = 0;
	std::vector<MarkType> MarkLog;
	std::vector<bool> OnMapAtSet;
};

struct Hover : FakeHover
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool OPENYR_SYSTEM_CALL Is_Powered() override { return Powered; }
	bool Moving = true;
	bool Powered = true;
};

// A craft at `where` (the centre of (5, 8) unless said), under way (not
// FrozenStill, the constructor's true), its path delay running (no path is
// asked for), linked to its locomotor.
struct Rig
{
	explicit Rig(CoordStruct const & where = Centre(5, 8))
	{
		world->Reset();
		Unsorted::CurrentFrame = 101;
		Unit.Type = type;
		Unit.Owner = house;
		Place(Unit, where);
		Unit.FrozenStill = false;
		Unit.PathDelayTimer.Start(1000);
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
	}
	~Rig()
	{
		Unit.Type = nullptr;
		Loco.Owner = nullptr;
		Loco.LinkedTo = nullptr;
	}
	// Facing exactly toward its head-to spot.
	void Face()
	{
		Loco.LocomotionFacing.SetCurrent(Dir(Toward(Unit.Location, Loco.HeadToCoord)));
	}
	bool Process() { return Loco.HoverLocomotionClass::Process(); }
	TechnoArrayGuard Guard;
	Craft Unit;
	Hover Loco;
};

// --- Steer ----------------------------------------------------------------

void TestSteer()
{
	{
		// Not moving: nothing.
		Rig rig;
		rig.Loco.Moving = false;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.MaxSpeed = 0.25;
		rig.Loco.CurrentSpeed = 0.5;
		rig.Unit.SpeedPercentage = 0.5;
		rig.Loco.Steer();
		Check("not moving: nothing", rig.Loco.MaxSpeed == 0.25 && rig.Loco.CurrentSpeed == 0.5
			&& rig.Unit.SpeedPercentage == 0.5 && Desired(rig.Loco.LocomotionFacing) == 0);
		// Moving, heading nowhere: full speed asked, the next cell (none:
		// no destination); nothing else.
		rig.Loco.Moving = true;
		rig.Loco.HeadToCoord = Zero;
		rig.Loco.Steer();
		Check("heading nowhere: speed percentage 1.0, speeds kept", rig.Unit.SpeedPercentage == 1.0
			&& rig.Loco.MaxSpeed == 0.25 && rig.Loco.CurrentSpeed == 0.5 && rig.Unit.Unmarks == 0
			&& Same(rig.Loco.HeadToCoord, Zero));
	}
	{
		// Turning (a rate of turn of 256 a frame): not within an eighth of
		// a turn, no speed; the speed brakes by 1 / (0.03 x 900).
		Rig rig;
		rig.Loco.LocomotionFacing.SetROT(1);
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 0.5;
		rig.Loco.BoostSpeed = 1.7;
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0x1234));
		unsigned short const east = Toward(rig.Unit.Location, Centre(8, 8));
		rig.Loco.Steer();
		// (Current() has only begun the turn: still more than an eighth of
		// a turn off.)
		int const off = static_cast<short>(rig.Loco.LocomotionFacing.Current().Raw - east);
		Check("turning: toward the head-to spot, from north", Desired(rig.Loco.LocomotionFacing) == east
			&& (off < -0x2000 || off > 0x2000));
		Check("turning: no speed, boost kept, braking", rig.Loco.MaxSpeed == 0.0 && rig.Loco.BoostSpeed == 1.7
			&& rig.Loco.CurrentSpeed == FPU::Chop_Subtract(0.5, FPU::Chop_Divide(1.0, FPU::Chop_Multiply(Brake, 900.0))));
		Check("turning: the body not turned", Desired(rig.Unit.PrimaryFacing) == 0x1234);
	}
	{
		// Lined up, far (768 leptons, no destination): full speed; the
		// first two steps alike, boosted; accelerating by 1 / (0.03 x 900)
		// toward 1.0 (the boosted 1.3 capped). The body turns toward the
		// cell after the head-to spot along the first step (south).
		Rig rig;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Unit.PathDirections[0] = 4;
		rig.Unit.PathDirections[1] = 4;
		rig.Loco.Steer();
		Check("far: full speed, boosted", rig.Loco.MaxSpeed == 1.0 && rig.Loco.BoostSpeed == Boost);
		Check("far: accelerating", rig.Loco.CurrentSpeed == FPU::Chop_Add(FPU::Chop_Divide(1.0, FPU::Chop_Multiply(Acceleration, 900.0)), 0.0));
		CoordStruct const after{Centre(8, 8).X + Unsorted::AdjacentCoord[4].X, Centre(8, 8).Y + Unsorted::AdjacentCoord[4].Y, 0};
		Check("far: the body toward the cell beyond", Desired(rig.Unit.PrimaryFacing) == Toward(rig.Unit.Location, after)
			&& Toward(rig.Unit.Location, after) != Toward(rig.Unit.Location, Centre(8, 8)));
	}
	{
		// The three are read from the rules (+0x5D8, +0x5E0, +0x5E8): with
		// a boost of 1.5, an acceleration of 0.05 and a brake of 0.04 the
		// far craft is boosted to 1.5 and speeds up by 1 / (0.05 x 900),
		// the turning one brakes by 1 / (0.04 x 900).
		RulesClass * const rules = RulesClass::Instance;
		rules->HoverBoost = 1.5;
		rules->HoverAcceleration = 0.05;
		rules->HoverBrake = 0.04;
		Rig far;
		far.Loco.HeadToCoord = Centre(8, 8);
		far.Unit.PathDirections[0] = 4;
		far.Unit.PathDirections[1] = 4;
		far.Loco.Steer();
		Check("rules: the boost read", far.Loco.MaxSpeed == 1.0 && far.Loco.BoostSpeed == 1.5);
		Check("rules: the acceleration read",
			far.Loco.CurrentSpeed == FPU::Chop_Add(FPU::Chop_Divide(1.0, FPU::Chop_Multiply(0.05, 900.0)), 0.0)
			&& far.Loco.CurrentSpeed != FPU::Chop_Add(FPU::Chop_Divide(1.0, FPU::Chop_Multiply(Acceleration, 900.0)), 0.0));
		Rig turning;
		turning.Loco.LocomotionFacing.SetROT(1);
		turning.Loco.HeadToCoord = Centre(8, 8);
		turning.Loco.CurrentSpeed = 0.5;
		turning.Unit.PrimaryFacing.SetCurrent(Dir(0x1234));
		turning.Loco.Steer();
		Check("rules: the brake read", turning.Loco.MaxSpeed == 0.0
			&& turning.Loco.CurrentSpeed == FPU::Chop_Subtract(0.5, FPU::Chop_Divide(1.0, FPU::Chop_Multiply(0.04, 900.0))));
		rules->HoverBoost = Boost;
		rules->HoverAcceleration = Acceleration;
		rules->HoverBrake = Brake;
	}
	{
		// Near (200 leptons, no destination): half speed; two different
		// steps, no boost; the acceleration stops at the target.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 200, rig.Unit.Location.Y, 0};
		rig.Unit.PathDirections[0] = 4;
		rig.Unit.PathDirections[1] = 3;
		rig.Loco.BoostSpeed = 1.7;
		rig.Loco.CurrentSpeed = 0.49;
		rig.Loco.Steer();
		Check("near: half speed, no boost, capped at 0.5", rig.Loco.MaxSpeed == 0.5 && rig.Loco.BoostSpeed == 1.0
			&& rig.Loco.CurrentSpeed == 0.5);
	}
	{
		// A destination: its distance (with height) decides. 300 leptons
		// straight up is far (the table root of 90,000 truncated is not
		// under 256); 200 leptons away is near.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 100, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = CoordStruct{rig.Unit.Location.X, rig.Unit.Location.Y, 300};
		rig.Loco.Steer();
		Check("destination above: far", FPU::Ftol(Math::sqrt(90000.0)) >= 256 && rig.Loco.MaxSpeed == 1.0);
		rig.Loco.MovingDestination = CoordStruct{rig.Unit.Location.X + 120, rig.Unit.Location.Y + 160, 0};
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Face();
		rig.Loco.Steer();
		Check("destination 200 away: near", FPU::Ftol(Math::sqrt(40000.0)) < 256 && rig.Loco.MaxSpeed == 0.5);
	}
	{
		// Pushed (unknown_bool_70), not powered: the facing set at once,
		// full speed far away and the current speed 1.0; the body left
		// alone.
		Rig rig;
		rig.Loco.LocomotionFacing.SetROT(1);
		rig.Loco.Powered = false;
		rig.Loco.unknown_bool_70 = true;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0x1234));
		rig.Loco.Steer();
		unsigned short const east = Toward(rig.Unit.Location, Centre(8, 8));
		Check("pushed: facing at once", rig.Loco.LocomotionFacing.Current().Raw == east);
		Check("pushed: full speed, current 1.0, no boost", rig.Loco.MaxSpeed == 1.0 && rig.Loco.CurrentSpeed == 1.0
			&& rig.Loco.BoostSpeed == 1.0);
		Check("pushed: the body left alone", Desired(rig.Unit.PrimaryFacing) == 0x1234);
		// Not pushed, not powered: no speed (lined up or not); braking
		// stops at zero.
		rig.Loco.unknown_bool_70 = false;
		rig.Loco.CurrentSpeed = 0.02;
		rig.Loco.Steer();
		Check("not powered: no speed, braked to 0", rig.Loco.MaxSpeed == 0.0 && rig.Loco.CurrentSpeed == 0.0);
	}
	{
		// A tunnel step twice: boosted (8 is not -1) but the body turns
		// toward the head-to spot itself; the half speed boosted is the
		// target (1.3 x 0.5).
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 150, rig.Unit.Location.Y + 100, 0};
		rig.Unit.PathDirections[0] = 8;
		rig.Unit.PathDirections[1] = 8;
		rig.Loco.CurrentSpeed = 0.64;
		rig.Loco.Steer();
		Check("tunnel steps: boosted, the target 0.65", rig.Loco.MaxSpeed == 0.5 && rig.Loco.BoostSpeed == Boost
			&& rig.Loco.CurrentSpeed == FPU::Chop_Multiply(Boost, 0.5));
		Check("tunnel steps: the body toward the head-to spot",
			Desired(rig.Unit.PrimaryFacing) == Toward(rig.Unit.Location, rig.Loco.HeadToCoord));
	}
}

// --- Process --------------------------------------------------------------

void TestProcess()
{
	int const level = InitialValues::g_a8f1c0;
	int const bridge = InitialValues::g_a8f1b4;
	{
		// Not moving: only the tail (a kick turning the body 3 x 256, one
		// less afterwards); answers Is_Moving.
		Rig rig;
		rig.Loco.Moving = false;
		rig.Loco.unknown_bool_68 = true;
		rig.Loco.unknown_int_6C = 3;
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0x1000));
		CoordStruct const before = rig.Unit.Location;
		Check("not moving: false", !rig.Process());
		Check("not moving: still", Same(rig.Unit.Location, before) && rig.Unit.MarkLog.empty());
		Check("kick: turned, one less, still kicking", rig.Unit.PrimaryFacing.Current().Raw == 0x1300
			&& rig.Loco.unknown_int_6C == 2 && rig.Loco.unknown_bool_68 && rig.Unit.Bombs == 0);
		// Dead after the steering: false at once, the kick not touched.
		rig.Loco.Moving = true;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Unit.IsAlive = false;
		Check("dead: false", !rig.Process());
		Check("dead: nothing more", rig.Loco.unknown_int_6C == 2 && Same(rig.Unit.Location, before));
	}
	{
		// Under way within its cell: 40 leptons along LocomotionFacing,
		// IsOnMap cleared meanwhile, no marks; answers true.
		Rig rig;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Face();
		CoordStruct const before = rig.Unit.Location;
		unsigned short const east = Toward(before, Centre(8, 8));
		Check("within its cell: true", rig.Process());
		CoordStruct const expected = Step(before, east, 40);
		Check("within its cell: stepped", LevelSame(rig.Unit.Location, expected) && expected.X == before.X + 40 && expected.Y == before.Y);
		Check("within its cell: off the map while set, back on, no marks", rig.Unit.OnMapAtSet.size() == 1 && !rig.Unit.OnMapAtSet[0]
			&& rig.Unit.IsOnMap && rig.Unit.MarkLog.empty() && rig.Unit.Unmarks == 0);
	}
	{
		// Into the next cell: marked up and down around it; a bridge head
		// there, the craft as high as a bridge: onto the bridge.
		Rig rig(CoordStruct{5 * 256 + 250, 8 * 256 + 128, 0});
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.Height = bridge;
		rig.Face();
		world->At(6, 8).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		CoordStruct const expected = Step(before, Toward(before, Centre(8, 8)), 40);
		Check("next cell: stepped", LevelSame(rig.Unit.Location, expected) && expected.X / 256 == 6);
		Check("next cell: up, set, down", rig.Unit.MarkLog.size() == 2 && rig.Unit.MarkLog[0] == MarkType::Up
			&& rig.Unit.MarkLog[1] == MarkType::Down && rig.Unit.OnMapAtSet.size() == 1 && !rig.Unit.OnMapAtSet[0]
			&& rig.Unit.IsOnMap);
		Check("next cell: onto the bridge", rig.Unit.OnBridge);
	}
	{
		// A bridge head, one lepton too low: not onto it. Then on a bridge
		// into a cell that is no bridge head: off it.
		Rig rig(CoordStruct{5 * 256 + 250, 8 * 256 + 128, 0});
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.Height = bridge - 1;
		rig.Face();
		world->At(6, 8).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		rig.Process();
		Check("bridge head, too low: not on it", !rig.Unit.OnBridge && rig.Unit.Location.X / 256 == 6);
		world->At(6, 8).Flags = 0;
		rig.Unit.Location.X = 6 * 256 + 250;
		rig.Unit.OnBridge = true;
		rig.Unit.Height = bridge;
		rig.Face();
		rig.Process();
		Check("no bridge head ahead: off the bridge", !rig.Unit.OnBridge && rig.Unit.Location.X / 256 == 7);
	}
	{
		// Standing still with somewhere to go: the spot it stood on let go,
		// no longer frozen or waiting.
		Rig rig;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.FrozenStill = true;
		rig.Unit.IsWaitingBlockagePath = true;
		rig.Face();
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		Check("standing: let go where it stood, moving", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, before)
			&& !rig.Unit.FrozenStill && !rig.Unit.IsWaitingBlockagePath && rig.Unit.Location.X == before.X + 40);
	}
	{
		// Getting going: no speed, facing exactly toward the head-to spot
		// in its own cell: full speed, the speed percentage 1.0 and the
		// next cell (the head-to cell let go first; no destination: 0).
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 60, rig.Unit.Location.Y, 0};
		rig.Unit.SpeedPercentage = 0.3;
		rig.Face();
		CoordStruct const head = rig.Loco.HeadToCoord;
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		Check("getting going, own cell: full speed, next cell", rig.Loco.MaxSpeed == 1.0 && rig.Unit.SpeedPercentage == 1.0
			&& rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, head) && Same(rig.Loco.HeadToCoord, Zero)
			&& Same(rig.Unit.Location, before));
	}
	{
		// ... the head-to spot in another cell: full speed, no next cell.
		Rig rig;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Unit.SpeedPercentage = 0.3;
		rig.Face();
		rig.Process();
		Check("getting going, other cell: full speed, head kept", rig.Loco.MaxSpeed == 1.0 && rig.Unit.SpeedPercentage == 1.0
			&& rig.Unit.Unmarks == 0 && Same(rig.Loco.HeadToCoord, Centre(8, 8)));
		// One step off the facing (a rate of turn of one step a frame, so
		// the steering's turn takes a frame): not getting going.
		rig.Unit.SpeedPercentage = 0.3;
		rig.Loco.LocomotionFacing.ROT.Raw = 1;
		rig.Loco.LocomotionFacing.SetCurrent(Dir(static_cast<unsigned short>(Toward(rig.Unit.Location, Centre(8, 8)) + 1)));
		rig.Process();
		Check("one step off: speed percentage kept", rig.Unit.SpeedPercentage == 0.3);
	}
	{
		// Arrived (speed 40, 30 leptons away), no destination, no path:
		// frozen, not waiting, not pushed, heading nowhere; not at the
		// zero cell: no next cell. The step is still taken (no longer
		// heading anywhere, the spot not let go).
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.CurrentSpeed = 0.5;
		rig.Loco.unknown_bool_70 = true;
		rig.Unit.Speed = 80;
		rig.Unit.IsWaitingBlockagePath = true;
		rig.Face();
		CoordStruct const before = rig.Unit.Location;
		unsigned short const east = Toward(before, rig.Loco.HeadToCoord);
		rig.Process();
		Check("arrived: frozen, not waiting, not pushed, nowhere", rig.Unit.FrozenStill && !rig.Unit.IsWaitingBlockagePath
			&& !rig.Loco.unknown_bool_70 && Same(rig.Loco.HeadToCoord, Zero));
		Check("arrived: no next cell, stepped", rig.Unit.Claims == 0 && rig.Unit.Updates == 0 && rig.Unit.Unmarks == 0
			&& LevelSame(rig.Unit.Location, Step(before, east, 40)));
	}
	{
		// ... in the zero cell (the cell of a craft with no radio contact):
		// the next cell asked (0, heading nowhere): claimed where it is,
		// its position updated (2).
		Rig rig(CoordStruct{100, 100, 0});
		rig.Loco.HeadToCoord = CoordStruct{130, 100, 0};
		rig.Loco.CurrentSpeed = 0.5;
		rig.Unit.Speed = 80;
		rig.Face();
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		Check("zero cell: claimed, updated, stepped", rig.Unit.Claims == 1 && Same(rig.Unit.LastClaim, before)
			&& rig.Unit.Updates == 1 && rig.Unit.LastUpdate == 2 && rig.Unit.Location.X == before.X + 40);
	}
	{
		// Arrived with a destination and no path: the head-to cell let go,
		// claimed where it is, updated; then the step.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = Centre(10, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Face();
		CoordStruct const head = rig.Loco.HeadToCoord;
		CoordStruct const before = rig.Unit.Location;
		Check("destination, no path: true", rig.Process());
		Check("destination, no path: head let go, claimed, updated", rig.Unit.Unmarks == 1 && Same(rig.Unit.LastUnmarked, head)
			&& rig.Unit.Claims == 1 && Same(rig.Unit.LastClaim, before) && rig.Unit.Updates == 1
			&& rig.Unit.Location.X == before.X + 40);
		// Dead from the update: false, no step.
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Face();
		rig.Unit.DieOnUpdate = true;
		CoordStruct const there = rig.Unit.Location;
		Check("dead from the update: false", !rig.Process());
		Check("dead from the update: no step", Same(rig.Unit.Location, there) && rig.Unit.Updates == 2);
	}
	{
		// Arrived, a path east, the crate there refused: the next cell
		// answers 7 (no path, no destination); not in a tunnel: no
		// destination again, stopped; the step this frame is still taken.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = Centre(10, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.PathDirections[0] = 2;
		rig.Face();
		W14m::CrateProbe probe;
		probe.Put(world->At(6, 8), false);
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		Check("refused: the crate asked of (6, 8)", probe.Refused.size() == 1 && probe.Refused[0].X == 6
			&& probe.Refused[0].Y == 8 && probe.Houses.size() == 1 && probe.Houses[0] == rig.Unit.Owner);
		Check("refused: no destination twice, stopped", rig.Unit.DestinationsSet == 2 && rig.Unit.LastDestinationSet == nullptr
			&& rig.Loco.MaxSpeed == 0.0 && rig.Loco.CurrentSpeed == 0.0 && rig.Unit.SpeedPercentage == 0.0);
		Check("refused: still stepped", LevelSame(rig.Unit.Location, Step(before, Toward(before, CoordStruct{before.X + 30, before.Y, 0}), 40)));
	}
	{
		// ... the craft put in a tunnel meanwhile: false at once.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = Centre(10, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.PathDirections[0] = 2;
		rig.Face();
		W14m::CrateProbe probe;
		probe.Put(world->At(6, 8), false);
		probe.During = [&] { rig.Unit.TubeIndex = 0; };
		CoordStruct const before = rig.Unit.Location;
		Check("refused in a tunnel: false", !rig.Process() && probe.Refused.size() == 1);
		Check("refused in a tunnel: no step, told once", Same(rig.Unit.Location, before) && rig.Unit.DestinationsSet == 1);
		rig.Unit.TubeIndex = -1;
	}
	{
		// ... dead in the crate: the byte 7 (true), nothing more.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = Centre(10, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Loco.unknown_bool_68 = true;
		rig.Loco.unknown_int_6C = 3;
		rig.Unit.Speed = 40;
		rig.Unit.PathDirections[0] = 2;
		rig.Face();
		W14m::CrateProbe probe;
		probe.Put(world->At(6, 8), true);
		probe.Kill = &rig.Unit;
		CoordStruct const before = rig.Unit.Location;
		Check("dead in the crate: true", rig.Process() && !probe.HasCrate(world->At(6, 8)) && !rig.Unit.IsAlive);
		Check("dead in the crate: no step, no kick", Same(rig.Unit.Location, before) && rig.Loco.unknown_int_6C == 3);
	}
	{
		// ... blocked (2): stopped, no step.
		Rig rig;
		rig.Loco.HeadToCoord = CoordStruct{rig.Unit.Location.X + 30, rig.Unit.Location.Y, 0};
		rig.Loco.MovingDestination = Centre(10, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Unit.PathDirections[0] = 2;
		rig.Unit.OccupiedScripted = true;
		rig.Unit.Occupied = 2;
		rig.Face();
		W14m::CrateProbe probe;
		probe.Put(world->At(6, 8), true);
		CoordStruct const before = rig.Unit.Location;
		rig.Process();
		// The next cell's crate is picked up before the cell is asked
		// whether it is free (as in w13m_hover_test's refusals).
		Check("blocked: the crate picked up first", !probe.HasCrate(world->At(6, 8)));
		Check("blocked: stopped, no step", Same(rig.Unit.Location, before) && rig.Loco.MaxSpeed == 0.0
			&& rig.Loco.CurrentSpeed == 0.0 && rig.Unit.SpeedPercentage == 0.0 && Same(rig.Loco.HeadToCoord, Zero)
			&& rig.Unit.OccupiedAsked == 1);
	}
	{
		// The wake: every tenth frame, moving, on water, not on a bridge,
		// [General] Wake set: one at the craft (after its step).
		Rig rig;
		int const anims = AnimClass::Array.Count;
		int const destroyed = DestroyedObjects.Count;
		world->Rules.Wake = wake;
		world->At(5, 8).Land = LandType::Water;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Face();
		CoordStruct const start = rig.Unit.Location;
		Unsorted::CurrentFrame = 110;
		Game::IsActive = true;
		rig.Process();
		Game::IsActive = false;
		Check("wake: one, at the craft", AnimClass::Array.Count == anims + 1 && AnimClass::Array.Items[anims]->Type == wake
			&& AnimClass::Array.Items[anims]->Location.X == rig.Unit.Location.X
			&& AnimClass::Array.Items[anims]->Location.Y == rig.Unit.Location.Y);
		Game::IsActive = true;
		for (int i = anims; i < AnimClass::Array.Count; ++i) {
			AnimClass::Array.Items[i]->Limbo();
		}
		Game::IsActive = false;
		DropAnims(anims, destroyed);
		// Frame 111, on a bridge, on clear ground, no Wake: none (each
		// time from the same spot, within the water cell).
		Unsorted::CurrentFrame = 111;
		rig.Unit.Location = start;
		rig.Process();
		Unsorted::CurrentFrame = 120;
		rig.Unit.Location = start;
		rig.Unit.OnBridge = true;
		rig.Process();
		rig.Unit.OnBridge = false;
		world->At(5, 8).Land = LandType::Clear;
		Unsorted::CurrentFrame = 130;
		rig.Unit.Location = start;
		rig.Process();
		world->At(5, 8).Land = LandType::Water;
		world->Rules.Wake = nullptr;
		Unsorted::CurrentFrame = 140;
		rig.Unit.Location = start;
		rig.Process();
		Check("no wake: odd frame, bridge, ground, none set", AnimClass::Array.Count == anims);
		DropAnims(anims, destroyed);
	}
	{
		// The kick ends (-1 to 0): turned back 256, done; the cell is water
		// and the craft below a level over it: it falls.
		Rig rig;
		rig.Loco.Moving = false;
		rig.Loco.unknown_bool_68 = true;
		rig.Loco.unknown_int_6C = -1;
		rig.Unit.PrimaryFacing.SetCurrent(Dir(0x1000));
		world->At(5, 8).Land = LandType::Water;
		rig.Unit.Height = level - 1; // UpdateHeight sets Z from it first
		rig.Process();
		Check("kick ends on water, low: turned, done, falls", rig.Unit.PrimaryFacing.Current().Raw == 0x0F00
			&& rig.Loco.unknown_int_6C == 0 && !rig.Loco.unknown_bool_68 && rig.Unit.Bombs == 1);
		// Not powered: done at once, not turned; a level up: no fall.
		rig.Loco.Powered = false;
		rig.Loco.unknown_bool_68 = true;
		rig.Loco.unknown_int_6C = 5;
		rig.Unit.Height = level;
		rig.Process();
		Check("not powered, a level up: done, not turned, no fall", rig.Unit.PrimaryFacing.Current().Raw == 0x0F00
			&& rig.Loco.unknown_int_6C == 5 && !rig.Loco.unknown_bool_68 && rig.Unit.Bombs == 1);
		// On clear ground, low: no fall.
		world->At(5, 8).Land = LandType::Clear;
		rig.Loco.unknown_bool_68 = true;
		rig.Unit.Height = 0;
		rig.Process();
		Check("ground: no fall", !rig.Loco.unknown_bool_68 && rig.Unit.Bombs == 1);
	}
	{
		// LIBRARY Delta6 HoverDrownable=no (Phobos 0.5): no fall.
		CCINIClass rules;
		rules.WriteString("General", "HoverDrownable", "no");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&rules);
		Rig rig;
		rig.Loco.Moving = false;
		rig.Loco.unknown_bool_68 = true;
		rig.Loco.unknown_int_6C = -1;
		world->At(5, 8).Land = LandType::Water;
		rig.Unit.Height = level - 1;
		rig.Process();
		Check("HoverDrownable=no: the kick ends low on water, no fall", !rig.Loco.unknown_bool_68
			&& rig.Unit.Bombs == 0);
		Library::Clear();
		world->At(5, 8).Land = LandType::Clear;
	}
	{
		// LIBRARY Delta6 HoverLocomotorMakesWake=no (Phobos 0.5): no wake;
		// the type's MakesWake=yes: the wake again.
		std::strcpy(type->ID, "D6HOVER");
		CCINIClass rules;
		rules.WriteString("AudioVisual", "HoverLocomotorMakesWake", "no");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&rules);
		Library::Read_Techno_Type(type, &rules);
		Rig rig;
		int const anims = AnimClass::Array.Count;
		int const destroyed = DestroyedObjects.Count;
		world->Rules.Wake = wake;
		world->At(5, 8).Land = LandType::Water;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		rig.Unit.Speed = 40;
		rig.Face();
		CoordStruct const start = rig.Unit.Location;
		Unsorted::CurrentFrame = 110;
		Game::IsActive = true;
		rig.Process();
		Game::IsActive = false;
		Check("delta6 HoverLocomotorMakesWake=no: no wake", AnimClass::Array.Count == anims);
		rules.WriteString("D6HOVER", "MakesWake", "yes");
		Library::Read_Techno_Type(type, &rules);
		rig.Unit.Location = start;
		rig.Loco.HeadToCoord = Centre(8, 8);
		rig.Loco.CurrentSpeed = 1.0;
		Unsorted::CurrentFrame = 120;
		Game::IsActive = true;
		rig.Process();
		Game::IsActive = false;
		Check("delta6 MakesWake=yes over the switch: the wake", AnimClass::Array.Count == anims + 1
			&& AnimClass::Array.Items[anims]->Type == wake);
		// The walk locomotor's wake (Walk_Wake, from its Process): none by
		// default; WalkLocomotorMakesWake=yes: every tenth frame of moving
		// on water; not in Delta 5.
		CCINIClass walk;
		walk.WriteString("AudioVisual", "WalkLocomotorMakesWake", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&rules);
		Library::Read_Techno_Type(type, &rules);
		rules.WriteString("D6HOVER", "MakesWake", "no");
		Library::Read_Techno_Type(type, &rules);
		rig.Unit.Location = start;
		int const before = AnimClass::Array.Count;
		Unsorted::CurrentFrame = 130;
		Game::IsActive = true;
		Library::Delta6::Walk_Wake(&rig.Unit, true);
		Game::IsActive = false;
		Check("delta6 walk: no wake by default (and MakesWake=no)", AnimClass::Array.Count == before);
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&walk);
		Game::IsActive = true;
		Library::Delta6::Walk_Wake(&rig.Unit, true);
		int const walked = AnimClass::Array.Count - before;
		Unsorted::CurrentFrame = 131;
		Library::Delta6::Walk_Wake(&rig.Unit, true);
		Unsorted::CurrentFrame = 140;
		Library::Delta6::Walk_Wake(&rig.Unit, false);
		rig.Unit.OnBridge = true;
		Library::Delta6::Walk_Wake(&rig.Unit, true);
		rig.Unit.OnBridge = false;
		Game::IsActive = false;
		Check("delta6 WalkLocomotorMakesWake=yes: one on the tenth frame, moving, on water, off a bridge",
			walked == 1 && AnimClass::Array.Count == before + 1 && AnimClass::Array.Items[before]->Type == wake);
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&walk);
		Unsorted::CurrentFrame = 150;
		Game::IsActive = true;
		Library::Delta6::Walk_Wake(&rig.Unit, true);
		Game::IsActive = false;
		Check("delta5: no walk wake", AnimClass::Array.Count == before + 1);
		Game::IsActive = true;
		for (int i = anims; i < AnimClass::Array.Count; ++i) {
			AnimClass::Array.Items[i]->Limbo();
		}
		Game::IsActive = false;
		DropAnims(anims, destroyed);
		Library::Clear();
		world->Rules.Wake = nullptr;
		world->At(5, 8).Land = LandType::Clear;
		type->ID[0] = '\0';
	}
}

} // namespace

int main()
{
	world = new World;
	house = new HouseClass;
	type = new UnitTypeClass;
	type->SpeedType = 2;
	wake = new AnimTypeClass;
	wake->End = 10;
	wake->Rate = 1;
	TestSteer();
	TestProcess();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
