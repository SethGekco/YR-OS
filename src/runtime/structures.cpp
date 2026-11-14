#include "runtime/structures.h"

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
