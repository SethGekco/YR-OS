// VERIFIES 0x4AFF60
// VERIFIES 0x69F670
// VERIFIES 0x755A40
// The matrix a wheeled or tracked vehicle and a ship are drawn with on
// sloped ground (wave 13a): the slope matrix times the base's, the tilted
// matrix with the slope in it, and the blend between two slopes while the
// body tips. Expected values by hand: which path is taken, the cache key,
// and which matrices are multiplied in which order (the converted multiply
// 0x5AF980, slerp 0x646590 and quaternion conversion 0x646980 compute the
// products, as the executable calls them); the blended rotation is checked
// against its closed form (a rotation about X by 0.3 of 90 degrees).
#include "fakes.h"

#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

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

struct TestDrive : DriveLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
};

struct TestShip : ShipLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
};

bool SameMatrix(Matrix3D const & left, Matrix3D const & right)
{
	return std::memcmp(&left, &right, sizeof(Matrix3D)) == 0;
}

Matrix3D Product(Matrix3D const & a, Matrix3D const & b)
{
	Matrix3D result;
	Matrix3D_MatrixMultiply(&result, &a, &b);
	return result;
}

// A slope matrix of the test's own: a turn about Z by a quarter and a lift
// of 30 leptons (row-major, translation in the last column).
Matrix3D RampThree()
{
	Matrix3D ramp;
	Matrix3D_Set(&ramp, 0.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 30.0f);
	return ramp;
}

template<class Loco>
void TestSlopes(char const * name, Loco & loco, FakeUnit & unit)
{
	(void)name;
	LocomotionClass & base = loco;
	Matrix3D const ramp3 = RampThree();
	unit.AngleRotatedSideways = 0.0f;
	unit.AngleRotatedForwards = 0.0f;

	// Flat and upright: the identity times the base's matrix; the key takes
	// the ramp (0) and then the base's direction.
	loco.CurrentRamp = 0;
	loco.PreviousRamp = 0;
	loco.SlopeRate = 0;
	VoxelIndexKey key{1};
	VoxelIndexKey baseKey{1};
	Matrix3D identity;
	Matrix3D_MakeIdentity(&identity);
	Matrix3D const plain = base.LocomotionClass::Draw_Matrix(&baseKey);
	Check("flat: the identity times the base's", SameMatrix(loco.Draw_Matrix(&key), Product(identity, plain)));
	CheckIs("flat: the key", key.Value, (((1 << 6) + 0) << 5) | 4);

	// On ramp 3, fully tipped (no rate): ramp 3 times the base's.
	loco.CurrentRamp = 3;
	loco.PreviousRamp = 2;
	key.Value = 1;
	Check("ramp: the slope times the base's", SameMatrix(loco.Draw_Matrix(&key), Product(ramp3, plain)));
	CheckIs("ramp: the key takes the ramp", key.Value, (((1 << 6) + 3) << 5) | 4);
	key.Value = -1;
	loco.Draw_Matrix(&key);
	CheckIs("ramp: a void key stays void", key.Value, -1);
	Check("ramp: no key", SameMatrix(loco.Draw_Matrix(nullptr), Product(ramp3, base.LocomotionClass::Draw_Matrix(nullptr))));

	// The timer run out with a rate: fully tipped, the same.
	loco.SlopeRate = 10;
	loco.SlopeTimer.StartTime = Unsorted::CurrentFrame - 20;
	loco.SlopeTimer.TimeLeft = 10;
	key.Value = 1;
	Check("tipped over: the slope times the base's", SameMatrix(loco.Draw_Matrix(&key), Product(ramp3, plain))
		&& key.Value == ((((1 << 6) + 3) << 5) | 4));

	// Still tipping (7 of 10 frames left: 0.3): the tilted path, the key
	// voided; the slope matrix is the blend from ramp 2 to ramp 3 at 0.3,
	// lift and tilt the identity for an upright body (no angle, scales
	// whole): ((I * blend) * base) * I.
	loco.SlopeTimer.StartTime = Unsorted::CurrentFrame - 3;
	key.Value = 1;
	Matrix3D const drawn = loco.Draw_Matrix(&key);
	CheckIs("tipping: the key voided", key.Value, -1);
	Matrix3D blend;
	BlendVoxelRampMatrix(&blend, 2, 3, 0.3);
	Matrix3D const facing = base.LocomotionClass::Draw_Matrix(nullptr);
	Check("tipping: ((I * blend) * base) * I", SameMatrix(drawn, Product(Product(Product(identity, blend), facing), identity)));
	// The blend: 0.3 of a quarter turn about X (27 degrees: cos 0.89101,
	// sin 0.45399). The slerp runs on the game's table sine and arc
	// cosine, good to about 2e-4 here (0.891146 and 0.453717 measured).
	double const angle = 0.3 * 1.5707963267948966;
	Check("tipping: the blend turns 27 degrees about X", std::fabs(blend.row[1][1] - std::cos(angle)) < 1e-3
		&& std::fabs(std::fabs(blend.row[1][2]) - std::sin(angle)) < 1e-3 && std::fabs(blend.row[0][0] - 1.0) < 1e-6
		&& blend.row[0][3] == 0.0f && blend.row[2][3] == 0.0f);

	// Tilted sideways on flat ground, fully tipped: the tilted matrix
	// (the shared helper, identity slope).
	loco.SlopeRate = 0;
	loco.CurrentRamp = 0;
	unit.AngleRotatedSideways = 0.5f;
	key.Value = 7;
	VoxelIndexKey tiltedKey{7};
	Matrix3D const tilted = base.Tilted_Draw_Matrix(&tiltedKey);
	Check("tilted: the tilted matrix", SameMatrix(loco.Draw_Matrix(&key), tilted) && key.Value == -1 && tiltedKey.Value == -1);
	// Tilted on ramp 3: lift * ramp * base * tilt.
	loco.CurrentRamp = 3;
	Matrix3D const onRamp = loco.Draw_Matrix(nullptr);
	Check("tilted on a ramp: not the plain tilted matrix", !SameMatrix(onRamp, tilted));
	Check("tilted on a ramp: as the helper with the slope", SameMatrix(onRamp, base.Tilted_Draw_Matrix(nullptr, &ramp3)));
	unit.AngleRotatedSideways = 0.0f;
	loco.CurrentRamp = 0;
	loco.PreviousRamp = 0;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Unsorted::CurrentFrame = 100;
	TechnoArrayGuard guard;

	Matrix3D const savedRamps[4] = {VoxelRampMatrix[0], VoxelRampMatrix[1], VoxelRampMatrix[2], VoxelRampMatrix[3]};
	Quaternion const savedTurns[4] = {VoxelRampQuaternion[0], VoxelRampQuaternion[1], VoxelRampQuaternion[2],
		VoxelRampQuaternion[3]};
	VoxelRampMatrix[3] = RampThree();
	// Ramp 2 upright, ramp 3 a quarter turn about X.
	VoxelRampQuaternion[2] = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
	VoxelRampQuaternion[3] = Quaternion(static_cast<float>(std::sqrt(0.5)), 0.0f, 0.0f, static_cast<float>(std::sqrt(0.5)));

	// The blend helper: the same ramp is that ramp's matrix, the index not
	// checked against 0 (ramp 0 is VoxelRampMatrix[0], whatever it holds).
	Matrix3D out;
	Check("blend: the same ramp is its matrix", BlendVoxelRampMatrix(&out, 3, 3, 0.5) == &out
		&& SameMatrix(out, VoxelRampMatrix[3]));
	BlendVoxelRampMatrix(&out, 0, 0, 0.0);
	Check("blend: ramp 0 as stored", SameMatrix(out, VoxelRampMatrix[0]));
	BlendVoxelRampMatrix(&out, 2, 3, 0.0);
	Check("blend: none of the way is the first", std::fabs(out.row[1][1] - 1.0) < 1e-6 && std::fabs(out.row[2][2] - 1.0) < 1e-6);
	BlendVoxelRampMatrix(&out, 2, 3, 1.0);
	Check("blend: all of the way is the second (a quarter turn)", std::fabs(out.row[1][1]) < 1e-6
		&& std::fabs(std::fabs(out.row[1][2]) - 1.0) < 1e-6);

	static UnitTypeClass type;
	type.VoxelScaleX = 100.0;
	type.VoxelScaleY = 80.0;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	unit.PrimaryFacing = FacingClass(0);
	unit.PrimaryFacing.DesiredFacing.Raw = 0x2000; // north-east: direction 4 of 32
	unit.PrimaryFacing.StartFacing.Raw = 0x2000;

	TestDrive drive;
	drive.Owner = &unit;
	drive.LinkedTo = &unit;
	TestSlopes("drive", drive, unit);
	TestShip ship;
	ship.Owner = &unit;
	ship.LinkedTo = &unit;
	TestSlopes("ship", ship, unit);
	drive.Owner = drive.LinkedTo = nullptr;
	ship.Owner = ship.LinkedTo = nullptr;
	unit.Type = nullptr;

	for (int i = 0; i < 4; ++i) {
		VoxelRampMatrix[i] = savedRamps[i];
		VoxelRampQuaternion[i] = savedTurns[i];
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
