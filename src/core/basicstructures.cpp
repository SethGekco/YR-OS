#include "core/basicstructures.h"

// gamemd 0x45A130 RectangleStruct::RectangleStruct(Point2D const &, int, int)
RectangleStruct::RectangleStruct(Point2D const & position, int width, int height)
	: X(position.X)
	, Y(position.Y)
	, Width(width)
	, Height(height)
{
}

// gamemd 0x437F30 RectangleStruct::TopLeft() const (?)
Point2D RectangleStruct::TopLeft() const
{
	// The callers (CellClass::IncreaseTiberium 0x487190, the shape blitters
	// at 0x485590 and 0x437A10) take it of the result of Drawing::Union and
	// subtract TacticalClass::TacticalPos from it.
	return Point2D(X, Y);
}

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x459F60 CoordStruct::operator==(CoordStruct const &) const
bool operator==(Vector3D<int> const & left, Vector3D<int> const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// gamemd 0x413A30 CoordStruct::Coord2Cell() const (?)
CellStruct Coord2Cell(Vector3D<int> const & coords)
{
	// cdq; and edx, 0xFF; add; sar 8: a division rounding toward zero, of
	// which the low word is kept.
	return CellStruct(static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256));
}

// gamemd 0x487EE0 RectangleStruct::operator-(Point2D const &) const
RectangleStruct operator-(RectangleStruct const & rectangle, Point2D const & offset)
{
	return RectangleStruct{rectangle.X - offset.X, rectangle.Y - offset.Y, rectangle.Width, rectangle.Height};
}

// gamemd 0x437F10 Point2D::operator+(Point2D const &) const
Point2D operator+(Point2D const & left, Point2D const & right)
{
	// A thiscall with a hidden result: the argument's X plus this X, then
	// the same for Y.
	return Point2D(right.X + left.X, right.Y + left.Y);
}

// gamemd 0x4C1B50 Point2D::Magnitude() const (?)
int Magnitude(Point2D const & point)
{
	// Y squared first, then X squared, as the x87 code orders it; the
	// products of ints are exact in a double up to 2^26 each way.
	double const y = static_cast<double>(point.Y);
	double const x = static_cast<double>(point.X);
	return FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(y, y), FPU::Chop_Multiply(x, x))));
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for Point2D: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5D16C0 VectorClass<Point2D>::~VectorClass() (deleting)
// gamemd 0x5D1710 DynamicVectorClass<Point2D>::~DynamicVectorClass() (deleting)
template VectorClass<Point2D>::~VectorClass();
// gamemd 0x5D0920 VectorClass<Point2D>::Clear()
template void VectorClass<Point2D>::Clear();
// gamemd 0x5D05A0 DynamicVectorClass<Point2D>::Clear()
template void DynamicVectorClass<Point2D>::Clear();
// gamemd 0x5D09A0 VectorClass<Point2D>::GetItemIndex(Point2D const *) const
// gamemd 0x5D05D0 VectorClass<Point2D>::GetItemIndex(Point2D const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<Point2D>::GetItemIndex(Point2D const *) const;
