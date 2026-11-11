#include "bounce/bounceclass.h"

#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

// gamemd 0x4399A0 BounceClass::GetCoords(CoordStruct*)
CoordStruct * BounceClass::GetCoords(CoordStruct * result) const
{
	// From the disassembly (the pseudocode shows three bare _ftol calls):
	// each float through _ftol.
	int const x = FPU::Ftol(static_cast<double>(Coords.X));
	int const y = FPU::Ftol(static_cast<double>(Coords.Y));
	int const z = FPU::Ftol(static_cast<double>(Coords.Z));
	result->X = x;
	result->Y = y;
	result->Z = z;
	return result;
}

// gamemd 0x4399E0 BounceClass::GetDrawingMatrix(Matrix3D*)
Matrix3D * BounceClass::GetDrawingMatrix(Matrix3D * result) const
{
	// Built into a stack matrix and copied out, 12 words.
	Matrix3D matrix;
	Matrix3D::FromQuaternion(&matrix, &CurrentAngle);
	*result = matrix;
	return result;
}

// gamemd 0x4397E0 BounceClass::Initialize(CoordStruct const &, double, double, double, Vector3D<float> const &, double)
void BounceClass::Initialize(CoordStruct const & coords, double elasticity, double gravity, double maxVelocity,
	Vector3D<float> const & velocity, double angularVelocity)
{
	Elasticity = elasticity;   // +0x00
	Gravity = gravity;         // +0x08
	MaxVelocity = maxVelocity; // +0x10
	Coords.X = static_cast<float>(coords.X); // +0x18  fild / fstp float
	Coords.Y = static_cast<float>(coords.Y);
	Coords.Z = static_cast<float>(coords.Z);
	Velocity = velocity;       // +0x24

	// Three draws; the first is used last.
	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	int const first = random.RandomRanged(-0xFFFF, 0xFFFF);
	int const second = random.RandomRanged(-0xFFFF, 0xFFFF);
	int const third = random.RandomRanged(-0xFFFF, 0xFFFF);
	// Each times the float 1/65535 (0x7E3560), stored as a float.
	double const scale = 1.5259021893143654e-05; // the float constant's exact value
	float x = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(third), scale));
	float y = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(second), scale));
	float z = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(first), scale));
	// The length: y * y + z * z + x * x through the game's square root.
	double const sum = FPU::Chop_Add(
		FPU::Chop_Add(FPU::Chop_Multiply(y, y), FPU::Chop_Multiply(z, z)), FPU::Chop_Multiply(x, x));
	double const length = Math::sqrt(sum);
	if (length != 0.0) { // (an unordered comparison counts as equal: test ah, 0x40)
		x = FPU::Chop_To_Float(FPU::Chop_Divide(x, length));
		y = FPU::Chop_To_Float(FPU::Chop_Divide(y, length));
		z = FPU::Chop_To_Float(FPU::Chop_Divide(z, length));
	}
	Vector3D<float> const axis{x, y, z};
	Quaternion spin;
	Quaternion scratch;
	Quaternion::FromAxis(&spin, axis, static_cast<float>(angularVelocity));
	AngularVelocity.Assign(&scratch, spin); // +0x40

	Matrix3D identity;
	Matrix3D_MakeIdentity(&identity);
	Quaternion upright;
	Matrix3D::ToQuaternion(&upright, &identity);
	CurrentAngle.Assign(&scratch, upright); // +0x30
}
