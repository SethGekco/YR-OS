#include "runtime/homingstep.h"

#include "aircraft/aircraftclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The zero coordinate at 0xABEF10 (three constant zeros): no target.
CoordStruct const NoTarget{InitialValues::g_abef10, InitialValues::g_abef14, InitialValues::g_abef18};

// This file's copies of the height of a level (0xABEF50, 104 once the
// startup code has run) and of a bridge (0xABEF44, four levels).
int & LevelHeightCopy = InitialValues::g_abef50;
int & BridgeHeightCopy = InitialValues::g_abef44;

double const QuarterTurn = 0x1.921fb54442d18p+0;      // 0x7E2820, pi / 2
double const UnitsPerRadian = -0x1.45f07af68ecefp+13;  // 0x7E2818
double const RadiansPerUnit = -0x1.9222d989f5e57p-14;  // 0x7E2810

// The facing of an angle from Math::atan2: less a quarter turn, times the
// units per radian, truncated (_ftol), the low 16 bits.
unsigned short Facing_Of(double angle)
{
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, QuarterTurn), UnitsPerRadian)));
}

// The angle of a facing: the signed word less 0x3FFF (an int, fild), times
// the radians per unit.
double Angle_Of(unsigned short raw)
{
	return FPU::Chop_Multiply(static_cast<double>(static_cast<short>(raw) - 0x3FFF), RadiansPerUnit);
}

// fcomp against the 0.0 at 0x7E2800 with C3 tested: false for 0 (and NaN).
bool Not_Zero(double value)
{
	return value < 0.0 || value > 0.0;
}

// 32-bit wrapping sums and differences of the coordinates (add / sub).
int Wrap_Add(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) + static_cast<unsigned>(right));
}

int Wrap_Subtract(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) - static_cast<unsigned>(right));
}

// value * 6 as the lea / shl pair computes it, wrapping.
int Wrap_Times_Six(int value)
{
	return static_cast<int>(static_cast<unsigned>(value) * 6u);
}

// The truncated velocity added to `coord` (the components are converted in
// the order X, Y, Z; a component out of range gives _ftol's 0).
void Move(CoordStruct * coord, Vector3D<double> const & velocity)
{
	int const x = FPU::Ftol(velocity.X);
	int const y = FPU::Ftol(velocity.Y);
	int const z = FPU::Ftol(velocity.Z);
	*coord = CoordStruct(Wrap_Add(coord->X, x), Wrap_Add(coord->Y, y), Wrap_Add(coord->Z, z)); // 0x41C230
}

// The turn the step writes out three times: onto `target` when within
// `step` of it (0x5B2990), else `step` toward it by the sign of
// target - dir (0x5B2950). The same decisions as Dir_Step_Toward.
void Turn_Toward(DirStruct & dir, DirStruct const & target, DirStruct const & step)
{
	if (Dir_Within(dir, target, step)) {
		dir.Raw = target.Raw;
		return;
	}
	DirStruct apart{0, 0};
	Dir_Difference(&apart, target, dir);
	if (static_cast<short>(apart.Raw) < 0) {
		dir.Raw = static_cast<unsigned short>(dir.Raw - step.Raw);
	} else {
		dir.Raw = static_cast<unsigned short>(dir.Raw + step.Raw);
	}
}

// The climb of a velocity as a facing (the inlined atan2 of the height
// over the horizontal length, 0x41C350).
unsigned short Climb_Of(Vector3D<double> const & velocity)
{
	return Facing_Of(Math::atan2(velocity.Z, Math::Length(Vector2D<double>(velocity.X, velocity.Y))));
}

} // namespace

// gamemd 0x5B2A30 Vector3D<double>::Set_Pitch(DirStruct const &) (?)
void Vector_Set_Pitch(Vector3D<double> & vector, DirStruct const & pitch)
{
	// The old climb as Pitch_Facing (0x41C2E0) gives it, inlined: the
	// horizontal length first, X * X + Y * Y.
	double const across = FPU::Chop_Add(FPU::Chop_Multiply(vector.X, vector.X), FPU::Chop_Multiply(vector.Y, vector.Y));
	double const oldAngle = Angle_Of(Facing_Of(Math::atan2(vector.Z, Math::sqrt(across))));
	// The length summed Z * Z + X * X, then + Y * Y (not Math::Length's
	// order).
	double const squares = FPU::Chop_Add(
		FPU::Chop_Add(FPU::Chop_Multiply(vector.Z, vector.Z), FPU::Chop_Multiply(vector.X, vector.X)),
		FPU::Chop_Multiply(vector.Y, vector.Y));
	double const length = Math::sqrt(squares);
	if (Not_Zero(oldAngle)) {
		// cos is looked up twice. A cosine of 0 (a vertical old climb)
		// gives an infinite X and Y, as the masked x87 does.
		vector.X = FPU::Chop_Divide(vector.X, Math::cos(oldAngle));
		vector.Y = FPU::Chop_Divide(vector.Y, Math::cos(oldAngle));
	}
	double const angle = Angle_Of(pitch.Raw);
	vector.X = FPU::Chop_Multiply(Math::cos(angle), vector.X);
	vector.Y = FPU::Chop_Multiply(Math::cos(angle), vector.Y);
	vector.Z = FPU::Chop_Multiply(Math::sin(angle), length);
}

// gamemd 0x5B20F0 HomingFlightStep(CoordStruct *, Vector3D<double> *, CoordStruct const *, DirStruct *, bool, bool, bool, bool) (?)
int HomingFlightStep(CoordStruct * coord, Vector3D<double> * velocity, CoordStruct const * target, DirStruct * turn,
	bool targetIsAircraft, bool airburst, bool veryHigh, bool level)
{
	Vector3D<double> & speed = *velocity;

	if (target->X == NoTarget.X && target->Y == NoTarget.Y && target->Z == NoTarget.Z) {
		// No target: the climb turns toward 0x2000 by the whole turn, the
		// velocity takes it (Vector_Set_Pitch written out, with Pitch_Facing
		// called and Math::Length's sums), and only then does `coord`
		// move.
		DirStruct climb{Climb_Of(speed), 0};
		Turn_Toward(climb, DirStruct{0x2000, 0}, *turn);
		DirStruct old{0, 0};
		AircraftClass::Pitch_Facing(&old, speed); // 0x41C2E0
		double const oldAngle = Angle_Of(old.Raw);
		double const length = Math::Length(speed); // 0x41C3C0
		if (Not_Zero(oldAngle)) {
			speed.X = FPU::Chop_Divide(speed.X, Math::cos(oldAngle));
			speed.Y = FPU::Chop_Divide(speed.Y, Math::cos(oldAngle));
		}
		double const angle = Angle_Of(climb.Raw);
		speed.X = FPU::Chop_Multiply(Math::cos(angle), speed.X);
		speed.Y = FPU::Chop_Multiply(Math::cos(angle), speed.Y);
		// Z stays on the x87 stack (fstl) for the move below; with the
		// 53-bit precision control it is the stored double.
		speed.Z = FPU::Chop_Multiply(Math::sin(angle), length);
		Move(coord, speed);
		// The new speed: (Y * Y + X * X) + Z * Z, which is Math::Length's
		// sum (0x41C3C0) inlined.
		return FPU::Ftol(Math::Length(speed));
	}

	Move(coord, speed);
	int const reach = Math::Length(*coord - *target); // 0x437160, 0x41C380
	int const across = Magnitude(Point2D{coord->X, coord->Y} - Point2D{target->X, target->Y}); // 0x487F20, 0x4C1B50
	CoordStruct apart(Wrap_Subtract(target->X, coord->X), Wrap_Subtract(target->Y, coord->Y),
		Wrap_Subtract(target->Z, coord->Z)); // 0x41C230
	Vector3D<double> const toward(static_cast<double>(apart.X), static_cast<double>(apart.Y),
		static_cast<double>(apart.Z));

	// The heading (Y negated: the facing counts with the screen) turns
	// toward the target's by the whole turn, keeping the horizontal speed.
	DirStruct heading{Facing_Of(Math::atan2(-speed.Y, speed.X)), 0};
	DirStruct const aim{Facing_Of(Math::atan2(-toward.Y, toward.X)), 0};
	Turn_Toward(heading, aim, *turn);
	Vector2D<double> flat(speed.X, speed.Y);
	Math::MakeNonZero(flat); // 0x41C460, on the velocity's X and Y
	speed.X = flat.X;
	speed.Y = flat.Y;
	double const horizontal = Math::Length(flat); // 0x41C430
	double const headingAngle = Angle_Of(heading.Raw);
	speed.X = FPU::Chop_Multiply(Math::cos(headingAngle), horizontal);
	speed.Y = -FPU::Chop_Multiply(Math::sin(headingAngle), horizontal);

	DirStruct climb{Climb_Of(speed), 0};
	// The turn in 256ths of a circle, rounded: ((Raw >> 7) + 1) >> 1 of the
	// word (the original shifts the whole dword and masks the padding off).
	int const coarseTurn = (((turn->Raw >> 7) + 1) >> 1) & 0xFF;
	bool const farOff = airburst || across > (veryHigh ? 0x600 : 0x300);
	if (!targetIsAircraft && farOff && coarseTurn > 1) {
		// Height keeping: the ground six steps ahead (a bridge head's
		// bridge counts), and up to five levels over it by the distance
		// in cells, ten for Airburst or VeryHigh.
		int const stepX = FPU::Ftol(speed.X);
		int const stepY = FPU::Ftol(speed.Y);
		int const stepZ = FPU::Ftol(speed.Z);
		CoordStruct const ahead(Wrap_Add(coord->X, Wrap_Times_Six(stepX)), Wrap_Add(coord->Y, Wrap_Times_Six(stepY)),
			Wrap_Add(coord->Z, Wrap_Times_Six(stepZ))); // 0x41C230 twice
		int ground = MapClass::Instance.GetZPos(ahead); // 0x578080
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{ahead.X, ahead.Y}); // 0x565730
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
			ground += BridgeHeightCopy;
		}
		int levels = reach / 256;
		if (airburst || veryHigh) {
			levels = 10;
		} else if (levels >= 5) {
			levels = 5;
		}
		if (!level) {
			int const height = levels * LevelHeightCopy; // at most 10 levels
			int const excess = Wrap_Subtract(Wrap_Subtract(coord->Z, height), ground);
			if (excess < -20) {
				coord->Z = Wrap_Add(coord->Z, 18);
			} else if (excess > 20) {
				coord->Z = Wrap_Subtract(coord->Z, 18);
			}
			// Half the turn as a signed word, toward zero.
			DirStruct const halfTurn{static_cast<unsigned short>(static_cast<short>(turn->Raw) / 2), 0};
			int const halfLevel = LevelHeightCopy / 2;
			if (excess < -halfLevel) {
				Turn_Toward(climb, DirStruct{0x2000, 0}, halfTurn); // up
			} else if (excess > halfLevel) {
				Turn_Toward(climb, DirStruct{0x4800, 0}, halfTurn); // a little down
			} else {
				Dir_Step_Toward(climb, DirStruct{0x4000, 0}, halfTurn); // level
			}
		}
	} else if (!level) {
		// Straight at the target's climb, by half of turn + 0x100.
		DirStruct sum{0, 0};
		DirStruct step{0, 0};
		Dir_Quotient(&step, *Dir_Sum(&sum, *turn, DirStruct{0x100, 0}), 2);
		DirStruct wanted{0, 0};
		AircraftClass::Pitch_Facing(&wanted, toward); // 0x41C2E0
		Dir_Step_Toward(climb, wanted, step);
	}
	Vector_Set_Pitch(speed, climb);

	// The distance from before the turn, its height part quartered (toward
	// zero) or, for Airburst, dropped.
	apart.Z = airburst ? 0 : apart.Z / 4;
	return Math::Length(apart); // 0x41C380
}
