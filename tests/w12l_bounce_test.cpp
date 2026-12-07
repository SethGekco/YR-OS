// BounceClass's frame and the cliff direction it bounces off (wave 12b).
// VERIFIES 0x439B00 (BounceClass::Update)
// VERIFIES 0x439A10 (BounceClass::Energy)
// VERIFIES 0x4848B0 (CellClass::GetCliffDirection)
//
// Expected values by hand from the disassembly (the pseudocode drops the
// arguments of the _ftol calls). The world is the wave 10a 16 x 16 map of
// flat clear ground at level 0, LevelHeight 104; the slope matrix of a flat
// cell (VoxelRampMatrix[0], separately verified copy) is set to the
// identity, so a bounce off flat ground keeps X and Y and reverses Z,
// times the elasticity. The quaternion helpers (0x645D00 component access,
// 0x645ED0 product) and the cliff matrix (0x755C60) are converted (wave
// 12b, other ranges) and run as they are: the spin is a unit quaternion,
// so the angle (the identity) times it is the spin itself, exactly; the
// cliff table's entry for east (2) is set to a mirror in X, the others are
// zero. Values chosen so every sum and product is exact in float.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "bounce/bounceclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/quaternion.h"
#include "runtime/fixes.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int Lepton(int cell) { return cell * 256 + 128; }

BounceClass Make(float x, float y, float z, float vx, float vy, float vz, double gravity, double elasticity = 0.5)
{
	BounceClass bounce;
	bounce.Elasticity = elasticity;
	bounce.Gravity = gravity;
	bounce.MaxVelocity = 0.0;
	bounce.Coords = Vector3D<float>{x, y, z};
	bounce.Velocity = Vector3D<float>{vx, vy, vz};
	bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
	bounce.AngularVelocity = Quaternion(0.5f, 0.5f, -0.5f, 0.5f); // a unit quaternion
	return bounce;
}

bool Is(Vector3D<float> const & v, float x, float y, float z)
{
	return v.X == x && v.Y == y && v.Z == z;
}

bool SpinReversed(BounceClass const & b)
{
	return b.AngularVelocity.X == -0.5f && b.AngularVelocity.Y == -0.5f && b.AngularVelocity.Z == 0.5f
		&& b.AngularVelocity.W == 0.5f;
}

bool SpinKept(BounceClass const & b)
{
	return b.AngularVelocity.X == 0.5f && b.AngularVelocity.Y == 0.5f && b.AngularVelocity.Z == -0.5f
		&& b.AngularVelocity.W == 0.5f;
}

void TestEnergy()
{
	int const deck = InitialValues::g_89c76c;
	BounceClass b = Make(Lepton(5), Lepton(5), 50.7f, 3.9f, -4.2f, 1.5f, 0.5);
	// h 50, vx 3, vy -4, vz (50 * 0.5 + 1.5 = 26.5) 26: sqrt(701) = 26.47.
	CheckIs("energy: flat ground", b.Energy(), 26);
	world.At(5, 5).Flags |= 0x100;
	b.Coords.Z = static_cast<float>(deck) + 30.25f;
	// h deck + 30, over a bridge so 30: vz 16; sqrt(256 + 25) = 16.76.
	CheckIs("energy: above a bridge deck", b.Energy(), 16);
	b.Coords.Z = 20.0f;
	// Under the deck: h 20 kept; vz 11; sqrt(146) = 12.08.
	CheckIs("energy: under a bridge deck", b.Energy(), 12);
	world.At(5, 5).Flags = 0;
	world.At(5, 5).Level = 1;
	b.Coords.Z = 110.0f;
	// Ground at 104: h 6, vz 4; sqrt(16 + 25) = 6.4.
	CheckIs("energy: a raised cell", b.Energy(), 6);
	world.At(5, 5).Level = 0;
}

void TestAir()
{
	BounceClass b = Make(Lepton(5), Lepton(5), 1000.0f, 10.0f, 0.0f, 0.0f, 2.0);
	int const status = b.Update();
	CheckIs("air: no bounce", status, BounceClass::StatusNone);
	Check("air: gravity, then the move", Is(b.Velocity, 10.0f, 0.0f, -2.0f)
		&& Is(b.Coords, Lepton(5) + 10.0f, Lepton(5), 998.0f));
	Check("air: the spin kept", SpinKept(b));
	Check("air: the angle times the spin", b.CurrentAngle.X == 0.5f && b.CurrentAngle.Y == 0.5f && b.CurrentAngle.Z == -0.5f
		&& b.CurrentAngle.W == 0.5f);

	// The speed cap scales by the length over itself: nothing.
	b = Make(Lepton(5), Lepton(5), 1000.0f, 30.0f, 40.0f, 0.0f, 0.0);
	b.MaxVelocity = 1.0;
	CheckIs("cap: still in the air (energy 50)", b.Update(), BounceClass::StatusNone);
	Check("cap: the velocity is not capped", Is(b.Velocity, 30.0f, 40.0f, 0.0f));

	// Within 150 leptons of the ground but over nothing: still air.
	b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("low: over bare ground no bounce", b.Update(), BounceClass::StatusNone);
	Check("low: falls on", b.Coords.Z == 90.0f && b.Velocity.Z == -10.0f);
}

void TestGround()
{
	BounceClass b = Make(Lepton(5), Lepton(5), 5.0f, 0.0f, 0.0f, -10.0f, 1.0);
	CheckIs("ground: a bounce", b.Update(), BounceClass::StatusBounce);
	// Z 5 - 11 = -6, below ground: put on it. Velocity (0, 0, -11)
	// mirrored and halved.
	Check("ground: on the ground", b.Coords.Z == 0.0f);
	Check("ground: Z reversed and halved", Is(b.Velocity, 0.0f, 0.0f, 5.5f));
	Check("ground: the spin reversed", SpinReversed(b));

	// Too slow afterwards: energy (0, 0, 1) 1 < 2.5.
	b = Make(Lepton(5), Lepton(5), 1.0f, 0.0f, 0.0f, -1.0f, 1.0);
	CheckIs("ground: impact", b.Update(), BounceClass::StatusImpact);
	Check("ground: impact still bounced", b.Coords.Z == 0.0f && b.Velocity.Z == 1.0f);

	// More than 100 under the ground: not lifted, still bounces.
	b = Make(Lepton(5), Lepton(5), -150.0f, 0.0f, 0.0f, -10.0f, 0.0);
	b.Update();
	Check("deep: not put on the ground", b.Coords.Z == -160.0f && b.Velocity.Z == 5.0f);

	// A slope: its matrix turns the velocity (VoxelRampMatrix[1] a
	// swap of X and Z).
	Matrix3D & ramp = VoxelRampMatrix[1];
	ramp = Matrix3D{};
	ramp.row[0][2] = 1.0f;
	ramp.row[1][1] = 1.0f;
	ramp.row[2][0] = 1.0f;
	world.At(5, 5).SlopeIndex = 1;
	b = Make(Lepton(5), Lepton(5), 5.0f, 4.0f, 0.0f, -10.0f, 0.0);
	b.Update();
	// Ground on the slope: Coords below it in any case. The velocity
	// (4, 0, -10) seen in the slope's frame is (-10, 0, 4) (the transpose
	// swaps too), halved (-5, 0, 2), Z reversed (-5, 0, -2), turned back
	// (-2, 0, -5).
	Check("slope: turned, halved, reversed, turned back", Is(b.Velocity, -2.0f, 0.0f, -5.0f));
	world.At(5, 5).SlopeIndex = 0;
	ramp = Matrix3D{};
}

void TestDeck()
{
	int const deck = InitialValues::g_89c76c;
	world.At(5, 5).Flags |= 0x100;
	BounceClass b = Make(Lepton(5), Lepton(5), deck + 5.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("deck: from above a bounce", b.Update(), BounceClass::StatusBounce);
	Check("deck: on the deck", b.Coords.Z == static_cast<float>(deck) && b.Velocity.Z == 5.0f);

	b = Make(Lepton(5), Lepton(5), deck - 5.0f, 0.0f, 0.0f, 10.0f, 0.0);
	CheckIs("deck: from below a bounce", b.Update(), BounceClass::StatusBounce);
	Check("deck: 20 under the deck, going down", b.Coords.Z == static_cast<float>(deck - 20) && b.Velocity.Z == -5.0f);

	// Through the deck's height on the old cell only (the new cell has no
	// bridge): the old cell's flag counts too.
	world.At(5, 5).Flags = 0;
	world.At(4, 5).Flags |= 0x100;
	b = Make(Lepton(4) + 120.0f, Lepton(5), deck + 5.0f, 16.0f, 0.0f, -10.0f, 0.0);
	b.Update();
	Check("deck: the old cell's bridge counts", b.Coords.Z == static_cast<float>(deck));
	world.At(4, 5).Flags = 0;
}

void TestBuilding()
{
	Game::IsActive = true; // GetBuilding looks only in a game
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &building;

	BounceClass b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("building: a bounce", b.Update(), BounceClass::StatusBounce);
	Check("building: put on the ground", b.Coords.Z == 0.0f && b.Velocity.Z == 5.0f);

	b = Make(Lepton(5), Lepton(5), 300.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("building: 290 above: no bounce", b.Update(), BounceClass::StatusNone);

	type.LaserFence = true;
	building.LaserFenceFrame = 8;
	b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("fence: frame 8: no bounce", b.Update(), BounceClass::StatusNone);
	Check("fence: falls on", b.Coords.Z == 90.0f);
	building.LaserFenceFrame = 7;
	b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("fence: frame 7: a bounce", b.Update(), BounceClass::StatusBounce);
	type.LaserFence = false;

	// A one-cell building that undeploys into a vehicle: IsStrange
	// (slot 32) says so.
	int standIn = 0;
	type.UndeploysInto = reinterpret_cast<UnitTypeClass *>(&standIn); // only compared
	b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("vehicle building: no bounce", b.Update(), BounceClass::StatusNone);
	type.UndeploysInto = nullptr;

	cell.FirstObject = nullptr;
	cell.OverlayTypeIndex = 2; // a wall the executable knows
	b = Make(Lepton(5), Lepton(5), 100.0f, 0.0f, 0.0f, -10.0f, 0.0);
	CheckIs("wall: a bounce", b.Update(), BounceClass::StatusBounce);
	cell.OverlayTypeIndex = -1;
	Retire(building);
	Game::IsActive = false;
}

void TestCliff()
{
	Matrix3D & east = VoxelCliffMatrix[2];
	east = Matrix3D{};
	east.row[0][0] = -1.0f;
	east.row[1][1] = 1.0f;
	east.row[2][2] = 1.0f;
	world.At(6, 5).Level = 2; // ground at 208
	// Falling and thrown up the cliff: undone, turned by the cliff's
	// matrix for east (2), halved.
	BounceClass b = Make(Lepton(5), Lepton(5), 150.0f, 256.0f, 0.0f, -1.0f, 0.0);
	CheckIs("cliff: a bounce", b.Update(), BounceClass::StatusBounce);
	Check("cliff: back where it was", Is(b.Coords, Lepton(5), Lepton(5), 150.0f));
	// Only the east entry is not zero: mirrored means it was the one read.
	Check("cliff: east's matrix, mirrored and halved", Is(b.Velocity, -128.0f, 0.0f, -0.5f));
	Check("cliff: the spin stays reversed", SpinReversed(b));

	// Not falling: undone when it rose more than a lepton above its path.
	b = Make(Lepton(5), Lepton(5), 150.0f, 256.0f, 0.0f, 0.0f, 0.0);
	b.Update();
	Check("cliff, level: undone", Is(b.Coords, Lepton(5), Lepton(5), 150.0f) && Is(b.Velocity, -128.0f, 0.0f, 0.0f));

	// Coming down onto the cliff top: kept.
	b = Make(Lepton(5), Lepton(5), 250.0f, 256.0f, 0.0f, -60.0f, 0.0);
	// Energy (128, 0, 30): sqrt(17284) = 131.
	CheckIs("cliff top: a bounce", b.Update(), BounceClass::StatusBounce);
	Check("cliff top: on it", Is(b.Coords, Lepton(5) + 256.0f, Lepton(5), 208.0f) && Is(b.Velocity, 128.0f, 0.0f, 30.0f));

	// One level is no cliff.
	world.At(6, 5).Level = 1;
	b = Make(Lepton(5), Lepton(5), 50.0f, 256.0f, 0.0f, -1.0f, 0.0);
	b.Update();
	Check("one level: kept (no cliff matrix: X not mirrored)", b.Coords.Z == 104.0f && b.Velocity.X > 0.0f);
	world.At(6, 5).Level = 0;
	east = Matrix3D{};
}

void TestCliffDirection()
{
	CoordStruct const from{Lepton(5), Lepton(5), 0};
	CheckIs("direction: east", world.At(6, 5).GetCliffDirection(&from), 2);
	CheckIs("direction: north", world.At(5, 4).GetCliffDirection(&from), 0);
	CheckIs("direction: west", world.At(4, 5).GetCliffDirection(&from), 6);
	CheckIs("direction: south", world.At(5, 6).GetCliffDirection(&from), 4);
	CheckIs("direction: the same cell", world.At(5, 5).GetCliffDirection(&from), -1);

	// South-east (3): sides (6, 5) and (5, 6) against level 0 + 2.
	CheckIs("south-east: flat", world.At(6, 6).GetCliffDirection(&from), 3);
	world.At(6, 5).Level = 2;
	CheckIs("south-east: first side high: back one", world.At(6, 6).GetCliffDirection(&from), 2);
	world.At(5, 6).Level = 2;
	CheckIs("south-east: both high", world.At(6, 6).GetCliffDirection(&from), 3);
	world.At(6, 5).Level = 1;
	CheckIs("south-east: second only: forward one", world.At(6, 6).GetCliffDirection(&from), 4);
	world.At(5, 6).Level = 0;

	// South-west (5), dx = -1, dy = 1: the sides (5 + 1, 5) and (5, 5 - 1).
	world.At(6, 5).Level = 2;
	CheckIs("south-west: the swapped first side", world.At(4, 6).GetCliffDirection(&from), 4);
	world.At(6, 5).Level = 0;
	world.At(5, 4).Level = 3;
	CheckIs("south-west: the swapped second side", world.At(4, 6).GetCliffDirection(&from), 6);
	world.At(5, 4).Level = 0;
	world.At(4, 5).Level = 2;
	CheckIs("south-west: the near sides do not count", world.At(4, 6).GetCliffDirection(&from), 5);
	world.At(4, 5).Level = 0;

	// North-west (7): forward one is 8, not wrapped.
	world.At(5, 4).Level = 2;
	CheckIs("north-west: 7 + 1 unwrapped", world.At(4, 4).GetCliffDirection(&from), 8);
	world.At(5, 4).Level = 0;
	world.At(4, 5).Level = 2;
	CheckIs("north-west: back one", world.At(4, 4).GetCliffDirection(&from), 6);
	world.At(4, 5).Level = 0;

	// North-east (1): back one is 0.
	world.At(4, 5).Level = 2; // (5 + dy, 5) = (4, 5)
	CheckIs("north-east: back to 0", world.At(6, 4).GetCliffDirection(&from), 0);
	world.At(4, 5).Level = 0;

	// The limit is the start's level plus 2.
	world.At(5, 5).Level = 1;
	world.At(6, 5).Level = 2;
	CheckIs("south-east: 2 is not 1 + 2", world.At(6, 6).GetCliffDirection(&from), 3);
	world.At(6, 5).Level = 3;
	CheckIs("south-east: 3 is", world.At(6, 6).GetCliffDirection(&from), 2);
	world.At(6, 5).Level = 0;
	world.At(5, 5).Level = 0;

	// Further than a cell: the table is still read for 3 dy + dx within
	// -4 .. 4; outside it the executable reads the words next to it (FIX
	// CellCliffDirectionBound: -1).
	CheckIs("far: (3, 0) reads entry 3", world.At(8, 5).GetCliffDirection(&from), 4);
	if constexpr (Fixes::Enabled) {
		CheckIs("far: (0, 3) is past the table (fixed)", world.At(5, 8).GetCliffDirection(&from), -1);
		CheckIs("far: (0, -3) is before the table (fixed)", world.At(5, 2).GetCliffDirection(&from), -1);
	} else {
		// 0x81CD80: "Clas" of CellClass's type descriptor name.
		CheckIs("far: (0, 3) is past the table", world.At(5, 8).GetCliffDirection(&from), 0x73616C43);
		// 0x81CD38: the ore frame for four like neighbours.
		CheckIs("far: (0, -3) is before the table", world.At(5, 2).GetCliffDirection(&from), 6);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	World w;
	worldPointer = &w;
	Matrix3D & flat = VoxelRampMatrix[0];
	flat = Matrix3D{};
	flat.row[0][0] = 1.0f;
	flat.row[1][1] = 1.0f;
	flat.row[2][2] = 1.0f;

	TestEnergy();
	TestAir();
	TestGround();
	TestDeck();
	TestBuilding();
	TestCliff();
	TestCliffDirection();

	flat = Matrix3D{};
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
