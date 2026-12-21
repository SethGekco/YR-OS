// VERIFIES 0x4CF610
// VERIFIES 0x4CFB00
// VERIFIES 0x4CF830
// VERIFIES 0x4CFE80
// VERIFIES 0x4D0440
// VERIFIES 0x4D0430
// VERIFIES 0x4D0400
// VERIFIES 0x4D0490
// VERIFIES 0x4CCC80
// The aircraft locomotor's drawing, hunting and moving slots (wave 13a), on
// the wave 10a ground. Expected values by hand: the matrices are the
// rotations the disassembly applies, built here one by one; the random
// picks are predicted with a copy of the scenario's generator.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircrafttrackerclass.h"
#include "graphics/matrix3dmath.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "locomotion/flylocomotionclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstring>

using namespace W13f;

namespace {

World * world = nullptr;

constexpr int Frame = 100;

struct Things
{
	HouseTypeClass Country;
	HouseTypeClass Passive;
	HouseClass House;
	HouseClass Enemy;
	HouseClass Third;
	AircraftTypeClass Type;
	UnitTypeClass TankType;
	UnitTypeClass HiddenType;
	UnitTypeClass HarvesterType;
	Plane Jet;
	Vehicle Tank;
	FlyLocomotionClass Loco;
	Things()
	{
		Passive.MultiplayPassive = true;
		House.Type = &Country;
		Enemy.Type = &Country;
		Third.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Third.ArrayIndex = 2;
		TankType.LegalTarget = true;
		HiddenType.LegalTarget = true;
		HiddenType.Invisible = true;
		HarvesterType.LegalTarget = true;
		HarvesterType.Harvester = true;
		Tank.Type = &TankType;
		Tank.Owner = &Enemy;
		Jet.Type = &Type;
		Jet.Owner = &House;
	}
	~Things()
	{
		Jet.Target = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Tank.Type = nullptr;
		Tank.Owner = nullptr;
	}
};

void Ready(Things & t)
{
	world->Reset();
	Unsorted::CurrentFrame = Frame;
	t.Type.AirportBound = false;
	t.Type.Landable = true;
	t.Type.IsDropship = false;
	t.Type.Speed = 40;
	t.Type.FlightLevel = 600;
	t.Type.AuxSound1 = -1;
	t.Type.PitchSpeed = 0.25;
	t.Type.PitchAngle = 0.0;
	t.Type.RollAngle = 0.0;
	Plane & jet = t.Jet;
	jet.Height = 0;
	jet.Target = nullptr;
	jet.Ammo = 0;
	jet.IsLocked = false;
	jet.IsCrashing = false;
	jet.AngleRotatedSideways = 0.0f;
	jet.AngleRotatedForwards = 0.0f;
	jet.BeingWarpedOut = false;
	jet.CurrentMission = Mission::Guard;
	jet.LastFlightMapCoords = CellStruct{0, 0};
	jet.TargetsSet = 0;
	jet.LastTargetSet = nullptr;
	jet.PrimaryFacing = FacingClass(4);
	jet.PrimaryFacing.SetCurrent(Dir(0));
	jet.SecondaryFacing = FacingClass(4);
	jet.SecondaryFacing.SetCurrent(Dir(0));
	Place(jet, Centre(5, 5));
	t.TankType.FlightLevel = 300;
	Place(t.Tank, Centre(9, 9));
	t.Tank.Height = 0;
	t.Loco.~FlyLocomotionClass();
	new (&t.Loco) FlyLocomotionClass();
	t.Loco.Link_To_Object(&jet);
}

bool Is(CoordStruct const & coord, int x, int y, int z)
{
	return coord.X == x && coord.Y == y && coord.Z == z;
}

// The turn about Z for one of the 32 turret directions: (direction - 8)
// times -pi/16, on the x87 stack, stored as a float.
float Turn(int direction)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(direction - 8), -0.19634954084936207));
}

Matrix3D Turned(int direction)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	Matrix3D_RotateZ(&matrix, Turn(direction));
	return matrix;
}

void TestDrawMatrix(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	VoxelIndexKey key{};
	// On the ground: only turned to the turret, the direction above the
	// key's low three bits. North (0) is direction 0; east (0x4000) is 8,
	// no turn; 0xFC00 rounds up to 32, which wraps to 0.
	key.Value = 0;
	Check("ground north: turned", SameMatrix(loco.Draw_Matrix(&key), Turned(0)));
	CheckIs("ground north: key", key.Value, 0);
	jet.SecondaryFacing.SetCurrent(Dir(0x4000));
	key.Value = 0;
	Check("ground east: no turn", SameMatrix(loco.Draw_Matrix(&key), Turned(8)));
	CheckIs("ground east: key", key.Value, 8 << 3);
	jet.SecondaryFacing.SetCurrent(Dir(0xFC00));
	key.Value = 1;
	Check("ground 0xFC00: wraps to north", SameMatrix(loco.Draw_Matrix(&key), Turned(0)));
	CheckIs("ground 0xFC00: key", key.Value, 1);
	jet.SecondaryFacing.SetCurrent(Dir(0x1400)); // (5 + 1) >> 1 = 3
	key.Value = 0;
	Check("ground 0x1400: direction 3", SameMatrix(loco.Draw_Matrix(&key), Turned(3)));
	CheckIs("ground 0x1400: key", key.Value, 3 << 3);
	// Pitch and roll on the ground are not applied.
	t.Type.PitchAngle = 0.1;
	t.Type.RollAngle = 0.2;
	loco.CurrentSpeed = 1.0;
	key.Value = 0;
	Check("ground fast: no pitch", SameMatrix(loco.Draw_Matrix(&key), Turned(3)) && key.Value == 3 << 3);
	Check("no key: the same matrix", SameMatrix(loco.Draw_Matrix(nullptr), Turned(3)));

	// In the air, not faster than PitchSpeed: only turned.
	jet.Height = 100;
	loco.CurrentSpeed = 0.25;
	key.Value = 0;
	Check("air slow: only turned", SameMatrix(loco.Draw_Matrix(&key), Turned(3)) && key.Value == 3 << 3);
	// Faster: pitched (bit 2); the turret not turning: no roll.
	loco.CurrentSpeed = 0.5;
	Matrix3D pitched = Turned(3);
	Matrix3D_RotateY(&pitched, 0.1f);
	key.Value = 0;
	Check("air fast: pitched", SameMatrix(loco.Draw_Matrix(&key), pitched));
	CheckIs("air fast: key bit 2", key.Value, (3 << 3) | 4);
	// The turret turning clockwise: rolled by +RollAngle (bit 0).
	jet.SecondaryFacing.SetDesired(Dir(0x5400));
	Matrix3D rolled = pitched;
	Matrix3D_RotateX(&rolled, 0.2f);
	key.Value = 0;
	Check("air turning cw: rolled", SameMatrix(loco.Draw_Matrix(&key), rolled));
	CheckIs("air turning cw: key bits 2 and 0", key.Value, (3 << 3) | 4 | 1);
	// Counterclockwise: by -RollAngle (bit 1). (A fresh facing: SetCurrent
	// to the facing it shows leaves the desired one as it is.)
	jet.SecondaryFacing = FacingClass(4);
	jet.SecondaryFacing.SetCurrent(Dir(0x1400));
	jet.SecondaryFacing.SetDesired(Dir(0xD400));
	Matrix3D back = pitched;
	Matrix3D_RotateX(&back, -0.2f);
	key.Value = 0;
	Check("air turning ccw: rolled back", SameMatrix(loco.Draw_Matrix(&key), back));
	CheckIs("air turning ccw: key bits 2 and 1", key.Value, (3 << 3) | 4 | 2);
	// No pitch angle: rolled only.
	t.Type.PitchAngle = 0.0;
	Matrix3D onlyRolled = Turned(3);
	Matrix3D_RotateX(&onlyRolled, -0.2f);
	key.Value = 0;
	Check("air no pitch angle: rolled only", SameMatrix(loco.Draw_Matrix(&key), onlyRolled) && key.Value == ((3 << 3) | 2));
	// A NaN pitch angle counts as none.
	t.Type.PitchAngle = __builtin_nan("");
	key.Value = 0;
	Check("air NaN pitch angle: rolled only", SameMatrix(loco.Draw_Matrix(&key), onlyRolled) && key.Value == ((3 << 3) | 2));
	t.Type.PitchAngle = 0.1;
	jet.SecondaryFacing = FacingClass(4);
	jet.SecondaryFacing.SetCurrent(Dir(0x1400));

	// Crashing: leaned sideways and pitched forward (plus PitchAngle when
	// fast), the key -1.
	jet.IsCrashing = true;
	jet.AngleRotatedSideways = 0.3f;
	jet.AngleRotatedForwards = 0.4f;
	Matrix3D crash = Turned(3);
	Matrix3D_RotateX(&crash, 0.3f);
	Matrix3D_RotateY(&crash, FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(0.4f), 0.1)));
	key.Value = 0;
	Check("crashing fast: leaned and pitched", SameMatrix(loco.Draw_Matrix(&key), crash));
	CheckIs("crashing: key -1", key.Value, -1);
	loco.CurrentSpeed = 0.0;
	Matrix3D slowCrash = Turned(3);
	Matrix3D_RotateX(&slowCrash, 0.3f);
	Matrix3D_RotateY(&slowCrash, 0.4f);
	Check("crashing slow: the forward angle alone", SameMatrix(loco.Draw_Matrix(nullptr), slowCrash));
	// On the ground a crashing aircraft is only turned.
	jet.Height = 0;
	key.Value = 0;
	Check("crashing on the ground: turned", SameMatrix(loco.Draw_Matrix(&key), Turned(3)) && key.Value == 3 << 3);
}

void TestShadowMatrix(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	jet.SecondaryFacing.SetCurrent(Dir(0x4000)); // direction 8
	VoxelIndexKey key{};
	// A flat cell: ramp 0, turned; the key ((key << 6) + ramp) << 5 | the
	// direction.
	Matrix3D flat;
	CopyVoxelRampMatrix(&flat, 0);
	Matrix3D_RotateZ(&flat, Turn(8));
	key.Value = 5;
	Check("shadow flat", SameMatrix(loco.Shadow_Matrix(&key), flat));
	CheckIs("shadow flat: key", key.Value, ((5 << 6) << 5) | 8);
	// A ramp under it.
	world->At(5, 5).SlopeIndex = 3;
	Matrix3D ramp;
	CopyVoxelRampMatrix(&ramp, 3);
	Matrix3D_RotateZ(&ramp, Turn(8));
	key.Value = 5;
	Check("shadow ramp 3", SameMatrix(loco.Shadow_Matrix(&key), ramp));
	CheckIs("shadow ramp 3: key", key.Value, (((5 << 6) + 3) << 5) | 8);
	// A key of -1 stays.
	key.Value = -1;
	Check("shadow key -1: matrix", SameMatrix(loco.Shadow_Matrix(&key), ramp));
	CheckIs("shadow key -1: kept", key.Value, -1);
	// A Dropship's shadow is flat.
	t.Type.IsDropship = true;
	key.Value = 0;
	Check("shadow dropship: flat", SameMatrix(loco.Shadow_Matrix(&key), flat));
	CheckIs("shadow dropship: key", key.Value, 8);
	Check("shadow no key", SameMatrix(loco.Shadow_Matrix(nullptr), flat));
	t.Type.IsDropship = false;
	world->At(5, 5).SlopeIndex = 0;
}

void TestDrawPoint(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	// On the ground: no bob.
	Unsorted::CurrentFrame = 105;
	Point2D point = loco.Draw_Point();
	Check("ground: no bob", point.X == 0 && point.Y == 0);
	// In the air: the sine of frame % 20 tenths of pi, truncated: 1 at 5,
	// -1 at 15, 0 elsewhere.
	jet.Height = 100;
	for (int frame = 100; frame < 120; ++frame) {
		Unsorted::CurrentFrame = frame;
		int const expected = frame % 20 == 5 ? 1 : frame % 20 == 15 ? -1 : 0;
		point = loco.Draw_Point();
		Check("air: bob", point.X == 0 && point.Y == expected);
	}
	Unsorted::CurrentFrame = 105;
	// Landing, taking off, or a Dropship: no bob.
	loco.IsLanding = true;
	Check("landing: no bob", loco.Draw_Point().Y == 0);
	loco.IsLanding = false;
	loco.IsTakingOff = true;
	Check("taking off: no bob", loco.Draw_Point().Y == 0);
	loco.IsTakingOff = false;
	t.Type.IsDropship = true;
	Check("dropship: no bob", loco.Draw_Point().Y == 0);
	t.Type.IsDropship = false;
	Check("again: bob", loco.Draw_Point().Y == 1);
	{
		// Library Delta 6 (Phobos 0.5) FlyNoWobbles= ([AudioVisual], the
		// type's over it; neither: gamemd's IsDropship= rule).
		char saved[sizeof t.Type.ID];
		std::memcpy(saved, t.Type.ID, sizeof saved);
		std::strcpy(t.Type.ID, "W13FWOB");
		CCINIClass ini;
		ini.WriteString("AudioVisual", "FlyNoWobbles", "yes");
		auto read = [&](Library::Id id, CCINIClass & from) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&from);
			Library::Read_Techno_Type(&t.Type, &from);
		};
		read(Library::Id::Delta5, ini);
		Check("delta5 FlyNoWobbles=yes: bob", loco.Draw_Point().Y == 1);
		read(Library::Id::Delta6, ini);
		Check("delta6 [AudioVisual] FlyNoWobbles=yes: none", loco.Draw_Point().Y == 0);
		ini.WriteString("W13FWOB", "FlyNoWobbles", "no");
		read(Library::Id::Delta6, ini);
		Check("delta6 the type's =no over it: bob", loco.Draw_Point().Y == 1);
		t.Type.IsDropship = true;
		Check("delta6 =no on a dropship: bob", loco.Draw_Point().Y == 1);
		CCINIClass none;
		read(Library::Id::Delta6, none);
		Check("delta6 neither given: a dropship's none", loco.Draw_Point().Y == 0);
		t.Type.IsDropship = false;
		Check("delta6 neither given: bob", loco.Draw_Point().Y == 1);
		Library::Clear();
		std::memcpy(t.Type.ID, saved, sizeof saved);
	}
	// A vehicle has no IFlyControl: its landing altitude counts as 0.
	loco.Link_To_Object(&t.Tank);
	t.Tank.Height = 1;
	Check("vehicle in the air: bob", loco.Draw_Point().Y == 1);
	t.Tank.Height = 0;
	Check("vehicle on the ground: none", loco.Draw_Point().Y == 0);
	Unsorted::CurrentFrame = Frame;
}

// --- the hunter-seeker's target ---------------------------------------------

// TechnoClass::Array holds only `list` while a test runs.
struct OnlyThese
{
	explicit OnlyThese(std::initializer_list<TechnoClass *> list)
		: Saved(TechnoClass::Array.Items, TechnoClass::Array.Items + TechnoClass::Array.Count)
	{
		TechnoClass::Array.Count = 0;
		for (TechnoClass * const techno : list) {
			TechnoClass::Array.AddItem(techno);
		}
	}
	~OnlyThese()
	{
		TechnoClass::Array.Count = 0;
		for (TechnoClass * const techno : Saved) {
			TechnoClass::Array.AddItem(techno);
		}
	}
	std::vector<TechnoClass *> Saved;
};

// The pick RandomRanged(0, count - 1) makes next.
int NextPick(int count)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, count - 1);
}

struct Targets
{
	Vehicle A;
	Vehicle B;
	Vehicle C;
	Vehicle D;
	Targets(Things & t)
	{
		for (Vehicle * const v : {&A, &B, &C, &D}) {
			v->Type = &t.TankType;
			v->Owner = &t.Enemy;
			Place(*v, Centre(3, 3));
		}
	}
	~Targets()
	{
		for (Vehicle * const v : {&A, &B, &C, &D}) {
			v->Type = nullptr;
			v->Owner = nullptr;
		}
	}
};

void TestHunterSeeker(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	int const savedMode = SessionClass::Instance.GameMode;
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass * houses[3] = {&t.House, &t.Enemy, &t.Third};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	SessionClass::Instance.GameMode = 0;
	ScenarioClass::Instance->SpecialFlags = 0;
	{
		Targets x(t);
		// A target already: nothing.
		{
			OnlyThese only({&x.A});
			jet.Target = &t.Tank;
			loco.Acquire_Hunter_Seeker_Target();
			Check("has a target: nothing", jet.TargetsSet == 0 && jet.Target == &t.Tank);
			jet.Target = nullptr;
		}
		// The one enemy: taken. Its own aircraft, an ally's unit, the dead,
		// those in limbo, the dead-flagged, the invisible and the illegal
		// ones are not.
		{
			x.B.Owner = &t.House;          // its own house
			x.C.Health = 0;                // dead
			x.D.InLimbo = true;            // in limbo
			OnlyThese only({&jet, &x.A, &x.B, &x.C, &x.D});
			loco.Acquire_Hunter_Seeker_Target();
			Check("one enemy: taken", jet.TargetsSet == 1 && jet.Target == &x.A);
			jet.Target = nullptr;
			x.B.Owner = &t.Enemy;
			x.C.Health = 100;
			x.D.InLimbo = false;
		}
		{
			x.B.IsAlive = false;
			x.C.Type = &t.HiddenType;
			UnitTypeClass illegal;
			illegal.LegalTarget = false;
			x.D.Type = &illegal;
			OnlyThese only({&x.A, &x.B, &x.C, &x.D});
			loco.Acquire_Hunter_Seeker_Target();
			Check("not alive, invisible, illegal: left out", jet.TargetsSet == 2 && jet.Target == &x.A);
			jet.Target = nullptr;
			x.B.IsAlive = true;
			x.C.Type = &t.TankType;
			x.D.Type = &t.TankType;
		}
		// An ally of its house is left out.
		{
			t.House.Allies = 1u << 2;
			x.B.Owner = &t.Third;
			OnlyThese only({&x.B, &x.A});
			loco.Acquire_Hunter_Seeker_Target();
			Check("an ally: left out", jet.Target == &x.A);
			jet.Target = nullptr;
			t.House.Allies = 0;
			x.B.Owner = &t.Enemy;
		}
		// Nobody: no target.
		{
			OnlyThese only({&jet});
			loco.Acquire_Hunter_Seeker_Target();
			Check("nobody: none", jet.Target == nullptr && jet.TargetsSet == 3);
		}
		// Several: one at random, the list made from the last of the array
		// to the first.
		for (int round = 0; round < 6; ++round) {
			OnlyThese only({&x.A, &x.B, &x.C, &x.D});
			TechnoClass * const listed[4] = {&x.D, &x.C, &x.B, &x.A};
			TechnoClass * const expected = listed[NextPick(4)];
			loco.Acquire_Hunter_Seeker_Target();
			Check("several: the predicted pick", jet.Target == expected);
			jet.Target = nullptr;
		}
		// HarvesterImmune keeps Harvesters out.
		{
			x.A.Type = &t.HarvesterType;
			OnlyThese only({&x.A});
			loco.Acquire_Hunter_Seeker_Target();
			Check("harvester: taken without the flag", jet.Target == &x.A);
			jet.Target = nullptr;
			ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::HarvesterImmune);
			loco.Acquire_Hunter_Seeker_Target();
			Check("harvester immune: none", jet.Target == nullptr);
			ScenarioClass::Instance->SpecialFlags = 0;
			x.A.Type = &t.TankType;
		}
		// A multiplayer game with a human owner: the units of houses that
		// are not passive come first; aircraft are among them.
		SessionClass::Instance.GameMode = 1;
		t.House.IsHumanPlayer = true;
		{
			t.Third.Type = &t.Passive;
			x.A.Owner = &t.Third;
			OnlyThese only({&x.A, &x.B});
			for (int round = 0; round < 4; ++round) {
				loco.Acquire_Hunter_Seeker_Target();
				Check("human: the non-passive house first", jet.Target == &x.B);
				jet.Target = nullptr;
			}
			x.A.Owner = &t.Enemy;
			t.Third.Type = &t.Country;
		}
		{
			Plane other;
			t.Type.LegalTarget = true;
			other.Type = &t.Type;
			other.Owner = &t.Enemy;
			Place(other, Centre(2, 2));
			t.Third.Type = &t.Passive;
			x.A.Owner = &t.Third;
			OnlyThese only({&x.A, &other});
			loco.Acquire_Hunter_Seeker_Target();
			Check("human: an aircraft is preferred", jet.Target == &other);
			jet.Target = nullptr;
			x.A.Owner = &t.Enemy;
			t.Third.Type = &t.Country;
			other.Type = nullptr;
			other.Owner = nullptr;
			t.Type.LegalTarget = false;
		}
		// Only passive houses' units: those then.
		{
			t.Enemy.Type = &t.Passive;
			OnlyThese only({&x.A});
			loco.Acquire_Hunter_Seeker_Target();
			Check("human: the passive house's unit as a last resort", jet.Target == &x.A);
			jet.Target = nullptr;
			t.Enemy.Type = &t.Country;
		}
		// The computer with a chosen enemy house: that house's only.
		t.House.IsHumanPlayer = false;
		t.House.EnemyHouseIndex = 2;
		{
			x.B.Owner = &t.Third;
			OnlyThese only({&x.A, &x.B});
			for (int round = 0; round < 4; ++round) {
				loco.Acquire_Hunter_Seeker_Target();
				Check("computer: its enemy's only", jet.Target == &x.B);
				jet.Target = nullptr;
			}
			// Its enemy may even be an ally.
			t.House.Allies = 1u << 2;
			loco.Acquire_Hunter_Seeker_Target();
			Check("computer: its enemy even when allied", jet.Target == &x.B);
			jet.Target = nullptr;
			t.House.Allies = 0;
			x.B.Owner = &t.Enemy;
		}
		// No chosen enemy: any house not allied.
		t.House.EnemyHouseIndex = -1;
		{
			OnlyThese only({&x.A});
			loco.Acquire_Hunter_Seeker_Target();
			Check("computer without an enemy: any", jet.Target == &x.A);
			jet.Target = nullptr;
		}
	}
	SessionClass::Instance.GameMode = savedMode;
	ScenarioClass::Instance->SpecialFlags = savedFlags;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;

	// The two lists' constructor (0x4D0440): no items, nothing owned.
	VectorClass<ObjectClass *> list(0, nullptr);
	Check("vector: empty", list.Capacity == 0 && list.Items == nullptr);
}

// --- moving -------------------------------------------------------------------

void TestMoveTo(Things & t)
{
	Ready(t);
	FlyLocomotionClass & loco = t.Loco;
	Plane & jet = t.Jet;
	CoordStruct const there = Centre(7, 7);

	// Without power, warping or landing on that cell: nothing.
	loco.Powered = false;
	loco.Move_To(there);
	Check("unpowered: nothing", Is(loco.MovingDestination, 0, 0, 0) && !loco.HasMoveOrder && !loco.IsTakingOff);
	loco.Powered = true;
	jet.BeingWarpedOut = true;
	loco.Move_To(there);
	Check("warped out: nothing", Is(loco.MovingDestination, 0, 0, 0) && !loco.HasMoveOrder);
	jet.BeingWarpedOut = false;
	loco.IsLanding = true;
	loco.MovingDestination = there;
	loco.Move_To(CoordStruct{7 * 256 + 3, 7 * 256 + 250, 999});
	Check("landing on that cell: nothing", Is(loco.MovingDestination, there.X, there.Y, 0) && !loco.HasMoveOrder);
	// Landing elsewhere: told to move, and it takes off again.
	loco.Move_To(Centre(8, 7));
	Check("landing elsewhere: off again", Is(loco.MovingDestination, Centre(8, 7).X, Centre(8, 7).Y, 0)
		&& loco.HasMoveOrder && loco.IsTakingOff && !loco.IsLanding && loco.FlightLevel == 600);
	AircraftTrackerClass::Instance.Remove(&jet);

	// On the ground: takes off toward it; not climbing.
	Ready(t);
	loco.IsElevating = true;
	loco.Move_To(there);
	Check("ground: told to move", Is(loco.MovingDestination, there.X, there.Y, 0) && loco.HasMoveOrder);
	Check("ground: takes off", loco.IsTakingOff && loco.FlightLevel == 600);
	Check("ground: not climbing", !loco.IsElevating);
	AircraftTrackerClass::Instance.Remove(&jet);
	// An aircraft that cannot land always climbs.
	Ready(t);
	t.Type.Landable = false;
	loco.Move_To(there);
	Check("not landable: climbing", loco.IsElevating);
	AircraftTrackerClass::Instance.Remove(&jet);
	t.Type.Landable = true;
	// No health: no take off.
	Ready(t);
	jet.Health = 0;
	loco.Move_To(there);
	Check("no health: told, not off", loco.HasMoveOrder && !loco.IsTakingOff && loco.FlightLevel == 0);
	jet.Health = 100;
	// In the air: no take off again.
	Ready(t);
	jet.Height = 300;
	loco.Move_To(there);
	Check("air: told, no take off", loco.HasMoveOrder && !loco.IsTakingOff && loco.FlightLevel == 0);
	// Taking off already: not again (the flight level stays as it is).
	Ready(t);
	loco.IsTakingOff = true;
	loco.FlightLevel = 7;
	loco.Move_To(there);
	Check("taking off: not again", loco.IsTakingOff && loco.FlightLevel == 7);

	// Climbing: above 0x78 over the ground there; at 0x78 not.
	Ready(t);
	jet.Height = 300;
	loco.Move_To(Centre(7, 7, 0x79));
	Check("0x79 up: climbing", loco.IsElevating && loco.MovingDestination.Z == 0x79);
	loco.Move_To(Centre(7, 7, 0x78));
	Check("0x78 up: not", !loco.IsElevating);
	// Locked: climbing.
	jet.IsLocked = true;
	loco.Move_To(there);
	Check("locked: climbing", loco.IsElevating);
	jet.IsLocked = false;
	// Attacking with ammo: at the flight level over the ground, climbing.
	jet.Target = &t.Tank;
	jet.Ammo = 1;
	loco.Move_To(Centre(7, 7, 50));
	Check("attacking: at the flight level", Is(loco.MovingDestination, there.X, there.Y, 600) && loco.IsElevating);
	t.Type.FlightLevel = -1;
	world->Rules.FlightLevel = 1500;
	loco.Move_To(Centre(7, 7, 50));
	CheckIs("attacking: the rules' level for -1", loco.MovingDestination.Z, 1500);
	t.Type.FlightLevel = 600;
	// Raised ground: the level over it.
	world->At(7, 7).Level = 2;
	int const ground = MapClass::Instance.GetZPos(there);
	loco.Move_To(there);
	Check("attacking over raised ground", ground > 0 && loco.MovingDestination.Z == ground + 600);
	world->At(7, 7).Level = 0;
	// Without ammo: as told.
	jet.Ammo = 0;
	loco.Move_To(Centre(7, 7, 50));
	Check("target, no ammo: as told", loco.MovingDestination.Z == 50 && !loco.IsElevating);
	jet.Target = nullptr;

	// To the zero coordinate. On the ground: no destination, not climbing,
	// not landing.
	Ready(t);
	loco.MovingDestination = there;
	loco.IsElevating = true;
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("stop on the ground: no destination", Is(loco.MovingDestination, 0, 0, 0) && !loco.IsElevating
		&& !loco.IsLanding && !loco.HasMoveOrder);
	// In the air: lands where it is.
	Ready(t);
	jet.Height = 300;
	jet.Location.Z = 300;
	loco.FlightLevel = 600;
	loco.IsElevating = true;
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("stop in the air: lands here", Is(loco.MovingDestination, Centre(5, 5).X, Centre(5, 5).Y, 300)
		&& loco.IsLanding && loco.FlightLevel == 0 && !loco.IsElevating);
	// Landing already: no destination.
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("stop while landing: no destination", Is(loco.MovingDestination, 0, 0, 0) && loco.IsLanding);
	// Taking off on the ground: lands.
	Ready(t);
	loco.IsTakingOff = true;
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("stop taking off: lands", Is(loco.MovingDestination, Centre(5, 5).X, Centre(5, 5).Y, 0) && loco.IsLanding
		&& !loco.IsTakingOff);
	// Without power: nothing even then.
	Ready(t);
	jet.Height = 300;
	loco.Powered = false;
	loco.MovingDestination = there;
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("stop unpowered: nothing", Is(loco.MovingDestination, there.X, there.Y, 0) && !loco.IsLanding);
	loco.Powered = true;

	// A vehicle (no IFlyControl): its landing altitude is 0; it never
	// counts as an aircraft that cannot land.
	Ready(t);
	loco.Link_To_Object(&t.Tank);
	loco.Move_To(there);
	Check("vehicle: told, off", loco.HasMoveOrder && loco.IsTakingOff && loco.FlightLevel == 300 && !loco.IsElevating);
	t.Tank.Height = 10;
	loco.IsTakingOff = false;
	loco.Move_To(CoordStruct{0, 0, 0});
	Check("vehicle in the air: lands", loco.IsLanding && Is(loco.MovingDestination, Centre(9, 9).X, Centre(9, 9).Y, 0));
	t.Tank.Height = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	static Things things;
	TestDrawMatrix(things);
	TestShadowMatrix(things);
	TestDrawPoint(things);
	TestHunterSeeker(things);
	TestMoveTo(things);
	AircraftTrackerClass::Instance.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
