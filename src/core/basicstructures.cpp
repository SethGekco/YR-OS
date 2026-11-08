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
