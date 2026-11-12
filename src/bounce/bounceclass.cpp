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

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "tactical/tacticalclass.h"

namespace {

// The float position as integer leptons, each through _ftol (Z first in
// the original; the order changes nothing).
CoordStruct Truncated(Vector3D<float> const & coords)
{
	return CoordStruct{FPU::Ftol(coords.X), FPU::Ftol(coords.Y), FPU::Ftol(coords.Z)};
}

CellClass * CellAt(CoordStruct const & coords)
{
	return MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x87F7E8, 0x565730
}

} // namespace

// gamemd 0x439A10 BounceClass::Energy() const (?)
int BounceClass::Energy() const
{
	CoordStruct const where = Truncated(Coords); // +0x18
	int const ground = MapClass::Instance.GetZPos(where); // 0x578080
	int height = FPU::Ftol(FPU::Chop_Subtract(Coords.Z, static_cast<double>(ground)));
	int const bridge = InitialValues::g_89c76c; // the bridge deck's height
	if ((CellAt(where)->Flags & 0x100) != 0 && height >= bridge) { // +0x140, a bridge
		height -= bridge;
	}
	int const vx = FPU::Ftol(Velocity.X); // +0x24
	int const vy = FPU::Ftol(Velocity.Y);
	int const vz = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(height), Gravity), Velocity.Z)); // +0x08
	double const z = vz;
	double const x = vx;
	double const y = vy;
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(z, z), FPU::Chop_Multiply(x, x)),
		FPU::Chop_Multiply(y, y));
	return FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40
}

// gamemd 0x439B00 BounceClass::Update()
int BounceClass::Update()
{
	Vector3D<float> const oldCoords = Coords;     // +0x18
	Vector3D<float> const oldVelocity = Velocity; // +0x24
	double const elasticity = Elasticity;         // +0x00
	Velocity.Z = FPU::Chop_To_Float(FPU::Chop_Subtract(Velocity.Z, Gravity)); // +0x08
	if (MaxVelocity > 0.0) { // +0x10; the double 0.0 at 0x7E2800
		double const length = Math::Length(Velocity); // 0x43A130
		if (length > MaxVelocity) {
			// Quirk kept: the length is divided by itself, not into the
			// cap, so the velocity is scaled by 1.
			Math::Scale(Velocity, FPU::Chop_To_Float(FPU::Chop_Divide(length, length))); // 0x43A0D0
		}
	}
	CoordStruct oldPosition = Truncated(Coords);
	Math::Add(Coords, Velocity); // 0x43A100
	CoordStruct newPosition = Truncated(Coords);

	int const ground = MapClass::Instance.GetZPos(newPosition); // 0x578080
	int const deck = ground + InitialValues::g_89c76c;           // 0x89C76C, the bridge deck's height
	bool ontoDeck = false;   // fell through the deck from above
	bool underDeck = false;  // rose through it from below
	if ((CellAt(newPosition)->Flags & 0x100) != 0 || (CellAt(oldPosition)->Flags & 0x100) != 0) { // +0x140
		if (newPosition.Z < deck) {
			if (oldPosition.Z >= deck) {
				ontoDeck = true;
			}
		} else if (oldPosition.Z < deck) {
			underDeck = true;
		}
	}

	// Within 150 leptons above the ground over a building or a wall.
	bool onSomething = false;
	if (!ontoDeck && !underDeck && !(static_cast<double>(ground) > Coords.Z)
		&& !(FPU::Chop_Subtract(Coords.Z, 150.0) >= static_cast<double>(ground))) { // the float 150 at 0x7E3DA8
		CellClass * const cell = CellAt(newPosition);
		ObjectClass * const found = cell->GetBuilding(); // 0x47C520
		if (found != nullptr || cell->ConnectsToOverlay(-1, -1)) { // 0x480510
			onSomething = true;
			if (found != nullptr) {
				BuildingClass * const building = static_cast<BuildingClass *>(found);
				if (building->Type->LaserFence && static_cast<int>(building->LaserFenceFrame) >= 8) { // +0x520, +0x16BF; +0x618
					onSomething = false;
				}
				if (building->IsStrange()) { // slot 32
					onSomething = false;
				}
			}
		}
	}

	float const groundZ = FPU::Chop_To_Float(static_cast<double>(ground));
	bool const belowGround = !(Coords.Z >= groundZ);
	if (ontoDeck) {
		Coords.Z = FPU::Chop_To_Float(static_cast<double>(deck));
	} else if (underDeck) {
		Coords.Z = FPU::Chop_To_Float(static_cast<double>(deck - 20));
	} else if (belowGround || onSomething) {
		if (!(static_cast<double>(ground - 100) >= Coords.Z)) {
			Coords.Z = groundZ;
		}
	} else {
		// In the air: no bounce. The angle still turns.
		CurrentAngleTurns();
		return Energy() < 2.5 ? StatusImpact : StatusNone; // the double 2.5 at 0x7E3D80
	}

	// The bounce, in the frame of the slope under the new position.
	Matrix3D ramp;
	CopyVoxelRampMatrix(&ramp, TacticalClass::Instance->GetSlopeIndexAt(&newPosition)); // 0x887324; 0x6D6AD0, 0x7559B0
	Matrix3D inverse;
	Matrix3D_TransposeMatrix(&inverse, &ramp); // 0x5AFC20
	Vector3D<float> along{Velocity.X, -Velocity.Y, Velocity.Z};
	Vector3D<float> turned;
	Matrix3D_RotateVector(&turned, &inverse, &along); // 0x5AF4D0
	along = turned;
	Math::Scale(along, FPU::Chop_To_Float(elasticity));
	along.Z = -along.Z;
	Matrix3D_RotateVector(&turned, &ramp, &along);
	Velocity.X = turned.X;
	Velocity.Y = -turned.Y;
	Velocity.Z = turned.Z;
	// The spin reversed: its X, Y and Z negated through 0x645D00.
	for (int i = 0; i < 3; ++i) {
		float const part = -*AngularVelocity.Component(i); // +0x40; 0x645D00
		*AngularVelocity.Component(i) = part;
	}

	// A bounce up a cliff of two levels or more is undone.
	newPosition = Truncated(Coords);
	oldPosition = Truncated(oldCoords);
	int const rise = static_cast<signed char>(CellAt(newPosition)->Level) // +0x11B
		- static_cast<signed char>(CellAt(oldPosition)->Level);
	if (rise >= 2) {
		bool undo = false;
		if (!(oldVelocity.Z >= -0.0002) && Coords.Z > oldCoords.Z) { // the double at 0x7E3DA0
			undo = true;
		} else if (oldVelocity.Z >= -0.0003 // the double at 0x7E3D98
			&& !(FPU::Chop_Add(FPU::Chop_Add(oldVelocity.Z, oldCoords.Z), 1.0) >= Coords.Z)) { // the float 1 at 0x7E2AC8
			undo = true;
		}
		if (undo) {
			Coords = oldCoords;
			Velocity = oldVelocity;
			int const direction = CellAt(newPosition)->GetCliffDirection(&oldPosition); // 0x4848B0
			if (direction != -1) {
				Matrix3D cliff;
				Matrix3D const turn = *GetCliffMatrix(&cliff, direction); // 0x755C60
				Vector3D<float> result;
				Matrix3D_MatrixApply(&result, &turn, &Velocity); // 0x5AFB80
				Velocity = result;
				double const kept = Elasticity;
				Velocity.X = FPU::Chop_To_Float(FPU::Chop_Multiply(kept, Velocity.X));
				Velocity.Y = FPU::Chop_To_Float(FPU::Chop_Multiply(kept, Velocity.Y));
				Velocity.Z = FPU::Chop_To_Float(FPU::Chop_Multiply(kept, Velocity.Z));
			}
		}
	}
	CurrentAngleTurns();
	return Energy() < 2.5 ? StatusImpact : StatusBounce; // 0x439A10
}

// The end of the frame (not a function of its own): the angle becomes the
// angle times the spin (0x645ED0), assigned through 0x645D20.
void BounceClass::CurrentAngleTurns()
{
	Quaternion product;
	Quaternion * const turned = Quaternion::Multiply(&product, &CurrentAngle, &AngularVelocity); // +0x30, +0x40; 0x645ED0
	Quaternion scratch;
	CurrentAngle.Assign(&scratch, *turned);
}
