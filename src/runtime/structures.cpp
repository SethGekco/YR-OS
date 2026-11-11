#include "runtime/structures.h"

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
