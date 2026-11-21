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

// gamemd 0x437160 CoordStruct::operator-(CoordStruct const &) const
Vector3D<int> operator-(Vector3D<int> const & left, Vector3D<int> const & right)
{
	// A thiscall with a hidden result: this minus the argument, X, Y, Z.
	return Vector3D<int>(left.X - right.X, left.Y - right.Y, left.Z - right.Z);
}

// gamemd 0x6CE240 CoordStruct::operator+(CoordStruct const &) const
Vector3D<int> operator+(Vector3D<int> const & left, Vector3D<int> const & right)
{
	// A thiscall with a hidden result: the argument's X plus this X, then
	// Y, then Z.
	return Vector3D<int>(right.X + left.X, right.Y + left.Y, right.Z + left.Z);
}

// gamemd 0x710700 CoordStruct::operator/(int) const
Vector3D<int> operator/(Vector3D<int> const & coords, int divisor)
{
	// A thiscall with a hidden result: X, Y and Z each divided; the zero
	// divisor is tested first and gives the zero vector.
	if (divisor == 0) {
		return Vector3D<int>(0, 0, 0);
	}
	return Vector3D<int>(coords.X / divisor, coords.Y / divisor, coords.Z / divisor);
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
// gamemd 0x5D07F0 VectorClass<Point2D>::operator==(VectorClass<Point2D> const &) const
template bool VectorClass<Point2D>::operator==(VectorClass<Point2D> const &) const;
// gamemd 0x5D0850 VectorClass<Point2D>::SetCapacity(int, Point2D *)
template bool VectorClass<Point2D>::SetCapacity(int, Point2D *);
// gamemd 0x5D09C0 DynamicVectorClass<Point2D>::SetCapacity(int, Point2D *)
template bool DynamicVectorClass<Point2D>::SetCapacity(int, Point2D *);
// gamemd 0x5D0950 VectorClass<Point2D>::FindItemIndex(Point2D const &) const
template int VectorClass<Point2D>::FindItemIndex(Point2D const &) const;
// gamemd 0x5D0AA0 DynamicVectorClass<Point2D>::FindItemIndex(Point2D const &) const
template int DynamicVectorClass<Point2D>::FindItemIndex(Point2D const &) const;
// gamemd 0x5D05F0 VectorClass<Point2D>::GetItem(int) const
template Point2D VectorClass<Point2D>::GetItem(int) const;

// The VectorClass the executable holds for CoordStruct (RTTI
// TPoint3D<int>, vtable 0x7E4638): each slot is a template body of
// runtime/vectorclass.h again with 12-byte items. The destructor, Clear
// and GetItemIndex equal their references' pseudocode (ledger/vectors.tsv:
// 0x40BC60, 0x40BA50, 0x40B6D0); operator==, SetCapacity, FindItemIndex
// and GetItem differ from theirs only by the item compares and copies,
// three words each (by hand, wave 13b). GetItemIndex divides the byte
// distance unsigned by 12; for an item in the storage that is the
// template's pointer difference.
// gamemd 0x466080 VectorClass<CoordStruct>::~VectorClass() (deleting)
template VectorClass<Vector3D<int>>::~VectorClass();
// gamemd 0x465E10 VectorClass<CoordStruct>::operator==(VectorClass<CoordStruct> const &) const
template bool VectorClass<Vector3D<int>>::operator==(VectorClass<Vector3D<int>> const &) const;
// gamemd 0x465E70 VectorClass<CoordStruct>::SetCapacity(int, CoordStruct *)
template bool VectorClass<Vector3D<int>>::SetCapacity(int, Vector3D<int> *);
// gamemd 0x465F50 VectorClass<CoordStruct>::Clear()
template void VectorClass<Vector3D<int>>::Clear();
// gamemd 0x465F80 VectorClass<CoordStruct>::FindItemIndex(CoordStruct const &) const
template int VectorClass<Vector3D<int>>::FindItemIndex(Vector3D<int> const &) const;
// gamemd 0x465FD0 VectorClass<CoordStruct>::GetItemIndex(CoordStruct const *) const
template int VectorClass<Vector3D<int>>::GetItemIndex(Vector3D<int> const *) const;
// gamemd 0x465DE0 VectorClass<CoordStruct>::GetItem(int) const
template Vector3D<int> VectorClass<Vector3D<int>>::GetItem(int) const;
