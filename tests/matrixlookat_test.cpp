// VERIFIES 0x5AF550 (Matrix3D::LookAt1). The direction arithmetic is worked
// out by hand from the disassembly for each case (the squares, their sums,
// which quotient is which sine or cosine, and the zero branches); the game's
// own square root (Math::sqrt, table-driven) and the sine/cosine rotation
// forms, which have their own tests, turn those numbers into the expected
// matrix, compared bit for bit. The unit direction in the Z column is also
// checked against plain arithmetic.
#include "graphics/matrix3dmath.h"

#include "runtime/fpu.h"
#include "runtime/math.h"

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

// The identity at `from`, turned about Y, then X (sine negated), then Z.
Matrix3D Expected(Vector3D<float> const & from, float headingSine, float headingCosine, float climbSine,
	float climbCosine, float roll)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	matrix.row[0][3] = from.X;
	matrix.row[1][3] = from.Y;
	matrix.row[2][3] = from.Z;
	Matrix3D_RotateY(&matrix, headingSine, headingCosine);
	Matrix3D_RotateX(&matrix, -climbSine, climbCosine);
	Matrix3D_RotateZ(&matrix, roll);
	return matrix;
}

bool Same(Matrix3D const & a, Matrix3D const & b)
{
	if (std::memcmp(&a, &b, sizeof(Matrix3D)) == 0) {
		return true;
	}
	for (int row = 0; row < 3; ++row) {
		std::printf("  %g %g %g %g / %g %g %g %g\n", a.row[row][0], a.row[row][1], a.row[row][2], a.row[row][3],
			b.row[row][0], b.row[row][1], b.row[row][2], b.row[row][3]);
	}
	return false;
}

bool Near(float value, double wanted)
{
	return std::fabs(static_cast<double>(value) - wanted) < 5e-3;
}

float Quotient(double a, double b)
{
	return FPU::Chop_To_Float(FPU::Chop_Divide(a, b));
}

} // namespace

int main()
{
	Matrix3D look;

	// No direction at all: neither turn, only the place and the roll.
	{
		Vector3D<float> const from{5.0f, -7.0f, 11.0f};
		std::memset(&look, 0xCC, sizeof(look));
		Matrix3D_LookAt1(&look, &from, &from, 0.0f);
		Check("no direction: the place", look.row[0][3] == 5.0f && look.row[1][3] == -7.0f && look.row[2][3] == 11.0f);
		Check("no direction: neither turn", Same(look, Expected(from, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f)));
		Matrix3D_LookAt1(&look, &from, &from, 0.75f);
		Check("no direction: the roll alone", Same(look, Expected(from, 0.0f, 1.0f, 0.0f, 1.0f, 0.75f)));
	}

	// The place passes through additions of zero: no negative zeros left.
	{
		Vector3D<float> const from{-0.0f, -0.0f, -0.0f};
		Matrix3D_LookAt1(&look, &from, &from, 0.0f);
		Check("negative zeros come out positive", !std::signbit(look.row[0][3]) && !std::signbit(look.row[1][3])
			&& !std::signbit(look.row[2][3]) && look.row[0][3] == 0.0f && look.row[1][3] == 0.0f && look.row[2][3] == 0.0f);
	}

	// Straight up Y by 9: the squares of X and Z are 0, so the flat length
	// is 0 (no heading); the length is sqrt(81); climb sine 9 / length,
	// cosine 0 / length.
	{
		Vector3D<float> const from{1.0f, 2.0f, 3.0f};
		Vector3D<float> const to{1.0f, 11.0f, 3.0f};
		float const length = FPU::Chop_To_Float(Math::sqrt(81.0));
		Matrix3D_LookAt1(&look, &from, &to, 0.0f);
		Check("up Y: no heading, full climb", Same(look, Expected(from, 0.0f, 1.0f, Quotient(9.0, length), 0.0f, 0.0f)));
		Check("up Y: the Z column is +Y", Near(look.row[0][2], 0.0) && Near(look.row[1][2], 1.0) && Near(look.row[2][2], 0.0));
		// Down Y: the sine is negative.
		Vector3D<float> const below{1.0f, -7.0f, 3.0f};
		Matrix3D_LookAt1(&look, &from, &below, 0.0f);
		Check("down Y", Same(look, Expected(from, 0.0f, 1.0f, Quotient(-9.0, length), 0.0f, 0.0f)));
		Check("down Y: the Z column is -Y", Near(look.row[0][2], 0.0) && Near(look.row[1][2], -1.0) && Near(look.row[2][2], 0.0));
	}

	// Along +X by 8: X squared 64, Z squared 0; length and flat length both
	// sqrt(64); climb sine 0, cosine flat / length; heading sine 8 / flat,
	// cosine 0 / flat.
	{
		Vector3D<float> const from{-4.0f, 0.5f, 2.0f};
		Vector3D<float> const to{4.0f, 0.5f, 2.0f};
		double const flat = Math::sqrt(64.0);
		float const length = FPU::Chop_To_Float(flat);
		Matrix3D_LookAt1(&look, &from, &to, 0.0f);
		Check("along X", Same(look, Expected(from, Quotient(8.0, flat), 0.0f, 0.0f, Quotient(flat, length), 0.0f)));
		Check("along X: the Z column is +X", Near(look.row[0][2], 1.0) && Near(look.row[1][2], 0.0) && Near(look.row[2][2], 0.0));
		Check("along X: the place", look.row[0][3] == -4.0f && look.row[1][3] == 0.5f && look.row[2][3] == 2.0f);
	}

	// Along -Z by 5: Z squared 25; heading sine 0 / flat, cosine -5 / flat.
	{
		Vector3D<float> const from{0.0f, 0.0f, 0.0f};
		Vector3D<float> const to{0.0f, 0.0f, -5.0f};
		double const flat = Math::sqrt(25.0);
		float const length = FPU::Chop_To_Float(flat);
		Matrix3D_LookAt1(&look, &from, &to, 0.0f);
		Check("along -Z", Same(look, Expected(from, 0.0f, Quotient(-5.0, flat), 0.0f, Quotient(flat, length), 0.0f)));
		Check("along -Z: the Z column is -Z", Near(look.row[0][2], 0.0) && Near(look.row[1][2], 0.0) && Near(look.row[2][2], -1.0));
	}

	// (3, 4, 12), rolled: squares 9, 16, 144; length sqrt(16 + 9 + 144) =
	// sqrt(169), flat length sqrt(9 + 144) = sqrt(153); climb 4 / length and
	// flat / length; heading 3 / flat and 12 / flat.
	{
		Vector3D<float> const from{1.0f, 2.0f, 3.0f};
		Vector3D<float> const to{4.0f, 6.0f, 15.0f};
		double const flat = Math::sqrt(153.0);
		float const length = FPU::Chop_To_Float(Math::sqrt(169.0));
		Matrix3D const expected = Expected(from, Quotient(3.0, flat), Quotient(12.0, flat), Quotient(4.0, length),
			Quotient(flat, length), 0.5f);
		Matrix3D_LookAt1(&look, &from, &to, 0.5f);
		Check("(3, 4, 12) rolled", Same(look, expected));
		// The roll turns the X and Y columns only: Z is the unit direction.
		Check("(3, 4, 12): the Z column is the unit direction", Near(look.row[0][2], 3.0 / 13.0)
			&& Near(look.row[1][2], 4.0 / 13.0) && Near(look.row[2][2], 12.0 / 13.0));
		Matrix3D_LookAt1(&look, &from, &to, 0.0f);
		Check("(3, 4, 12) level: the X column stays in the X-Z plane", Near(look.row[1][0], 0.0)
			&& Near(look.row[0][0], 12.0 / std::sqrt(153.0)) && Near(look.row[2][0], -3.0 / std::sqrt(153.0)));
		// Swapping the ends turns the direction around.
		Matrix3D_LookAt1(&look, &to, &from, 0.0f);
		Check("the other way", Same(look, Expected(to, Quotient(-3.0, flat), Quotient(-12.0, flat), Quotient(-4.0, length),
			Quotient(flat, length), 0.0f)));
		Check("the other way: the place is the first point", look.row[0][3] == 4.0f && look.row[1][3] == 6.0f && look.row[2][3] == 15.0f);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
