#include "runtime/structures.h"

#include "runtime/fixes.h"

#include "platform/com.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x42D510 CellStruct::operator+(CellStruct const &) const
CellStruct operator+(CellStruct const & left, CellStruct const & right)
{
	// Each sum is truncated back to 16 bits (the original packs the two
	// results into one word with CONCAT22).
	return CellStruct{static_cast<short>(left.X + right.X), static_cast<short>(left.Y + right.Y)};
}

// gamemd 0x588C60 CellStruct::operator-(CellStruct const &) const
CellStruct operator-(CellStruct const & left, CellStruct const & right)
{
	return CellStruct{static_cast<short>(left.X - right.X), static_cast<short>(left.Y - right.Y)};
}

// gamemd 0x50E470 CellStruct::operator==(CellStruct const &) const
bool operator==(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// gamemd 0x5AC370 CellStruct::operator!=(CellStruct const &) const
bool operator!=(CellStruct const & left, CellStruct const & right)
{
	return left.X != right.X || left.Y != right.Y;
}

// gamemd 0x588C40 CellStruct::operator+=(CellStruct const &)
CellStruct & operator+=(CellStruct & left, CellStruct const & right)
{
	left.X = static_cast<short>(left.X + right.X);
	left.Y = static_cast<short>(left.Y + right.Y);
	return left; // mov eax, ecx
}

// gamemd 0x487F20 Point2D::operator-(Point2D const &) const
Point2D operator-(Point2D const & left, Point2D const & right)
{
	return Point2D{left.X - right.X, left.Y - right.Y};
}

// gamemd 0x517310 SameXY(CoordStruct const &, CoordStruct const &) (?)
bool SameXY(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// gamemd 0x4265B0 Direction_Between(CoordStruct const &, CoordStruct const &) (?)
DirStruct * Direction_Between(DirStruct * result, CoordStruct const & from, CoordStruct const & to)
{
	if (from.X == to.X && from.Y == to.Y) {
		result->Raw = 0; // overwritten below
	}
	// fild / fisub: the differences are exact in a double.
	double const x = static_cast<double>(to.X) - static_cast<double>(from.X);
	double const y = static_cast<double>(from.Y) - static_cast<double>(to.Y);
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820, pi / 2
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818, -32767 / pi
	double const angle = Math::atan2(y, x); // 0x4CAE30
	result->Raw = static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian))); // 0x7C5F00
	return result;
}

// gamemd 0x5B2930 DirStruct::operator+(DirStruct const &) const (?)
DirStruct * Dir_Sum(DirStruct * result, DirStruct const & left, DirStruct const & right)
{
	result->Raw = static_cast<unsigned short>(right.Raw + left.Raw);
	return result;
}

// gamemd 0x5B2950 DirStruct::operator-(DirStruct const &) const (?)
DirStruct * Dir_Difference(DirStruct * result, DirStruct const & left, DirStruct const & right)
{
	result->Raw = static_cast<unsigned short>(left.Raw - right.Raw);
	return result;
}

// gamemd 0x5B2970 DirStruct::operator/(int) const (?)
DirStruct * Dir_Quotient(DirStruct * result, DirStruct const & dir, int divisor)
{
	// movswl, cltd, idiv: a 32-bit signed division.
	// -32768 / -1 cannot overflow in 32 bits.
	int quotient = static_cast<short>(dir.Raw);
	// FIX DirQuotientZero: the executable divides by a divisor of 0 (the
	// x86 divide error, a crash); this leaves the value undivided.
	if (!Fixes::Enabled || divisor != 0) {
		quotient /= divisor;
	}
	result->Raw = static_cast<unsigned short>(quotient);
	result->Padding = static_cast<unsigned short>(static_cast<unsigned>(divisor) >> 16);
	return result;
}

// gamemd 0x5B2990 DirStruct::Within(DirStruct const &, DirStruct const &) const (?)
bool Dir_Within(DirStruct const & dir, DirStruct const & other, DirStruct const & tolerance)
{
	int const limit = static_cast<short>(tolerance.Raw);
	int const apart = static_cast<short>(static_cast<unsigned short>(dir.Raw - other.Raw));
	return (limit < 0 ? -limit : limit) >= (apart < 0 ? -apart : apart);
}

// gamemd 0x5B29C0 DirStruct::Step_Toward(DirStruct const &, DirStruct const &) (?)
bool Dir_Step_Toward(DirStruct & dir, DirStruct const & target, DirStruct const & step)
{
	unsigned short const current = dir.Raw;
	int const limit = static_cast<short>(step.Raw);
	int const apart = static_cast<short>(static_cast<unsigned short>(current - target.Raw));
	if ((limit < 0 ? -limit : limit) >= (apart < 0 ? -apart : apart)) {
		dir.Raw = target.Raw;
		return true;
	}
	if (static_cast<short>(static_cast<unsigned short>(target.Raw - current)) < 0) {
		dir.Raw = static_cast<unsigned short>(current - step.Raw);
	} else {
		dir.Raw = static_cast<unsigned short>(step.Raw + current);
	}
	return false;
}

// gamemd 0x6614F0 ColorStruct::Save(IStream *) (?)
long Save_Color(IStream * stream, ColorStruct const & color)
{
	unsigned char const bytes[3] = {color.R, color.G, color.B};
	return stream->Write(bytes, 3, nullptr); // slot +0x10
}

// gamemd 0x661510 ColorStruct::Load(IStream *) (?)
long Load_Color(IStream * stream, ColorStruct & color)
{
	unsigned char bytes[3] = {color.R, color.G, color.B};
	long const result = stream->Read(bytes, 3, nullptr); // slot +0x0C
	// What a short read leaves is the colour as it was (the original
	// reads into the colour itself).
	color.R = bytes[0];
	color.G = bytes[1];
	color.B = bytes[2];
	return result;
}

// gamemd 0x50E430 ColorStruct::ColorStruct(unsigned char, unsigned char, unsigned char) (?)
void Set_Color(ColorStruct & color, unsigned char red, unsigned char green, unsigned char blue)
{
	color.R = red;
	color.G = green;
	color.B = blue;
}

// gamemd 0x517360 ColorStruct::Blend(int, ColorStruct const &) (?)
void Blend_Color(ColorStruct & color, unsigned ratio, ColorStruct const & other)
{
	int const share = static_cast<int>(ratio & 0xFF);
	// (difference * share) / 256 toward zero (the add of 0xFF for a
	// negative product before the shift), added to the byte.
	color.B = static_cast<unsigned char>(color.B + (static_cast<int>(other.B) - color.B) * share / 256);
	color.G = static_cast<unsigned char>(color.G + (static_cast<int>(other.G) - color.G) * share / 256);
	color.R = static_cast<unsigned char>(color.R + (static_cast<int>(other.R) - color.R) * share / 256);
}

// gamemd 0x5173F0 ColorStruct::DistanceSquared(ColorStruct const &) const (?)
int Color_Distance_Squared(ColorStruct const & color, ColorStruct const & other)
{
	int red = static_cast<int>(color.R) - other.R;
	if (red < 0) {
		red = -red;
	}
	int green = static_cast<int>(color.G) - other.G;
	if (green < 0) {
		green = -green;
	}
	int blue = static_cast<int>(color.B) - other.B;
	if (blue < 0) {
		blue = -blue;
	}
	return blue * blue + green * green + red * red;
}

// gamemd 0x517560 ColorStruct::operator==(ColorStruct const &) const (?)
bool Same_Color(ColorStruct const & left, ColorStruct const & right)
{
	return left.R == right.R && left.G == right.G && left.B == right.B;
}
