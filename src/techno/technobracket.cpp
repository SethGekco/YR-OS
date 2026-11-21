// TechnoClass's bracket lines (0x6F5EF0, 0x6F6030).

#include "techno/technoclass.h"

#include "tactical/tacticalclass.h"

namespace {

// (3 * end + other) / 4 on each axis (cdq / and 3 / add / sar 2: a
// division toward zero), made with Vector3D<int>'s constructor (0x41C230).
CoordStruct Quarter_Point(CoordStruct const & end, CoordStruct const & other)
{
	return CoordStruct{(other.X + end.X * 3) / 4, (other.Y + end.Y * 3) / 4, (other.Z + end.Z * 3) / 4};
}

// The line from the higher of `end` and `point` (`end` when its Z is above
// the point's) to the other.
void Draw_From_Higher(CoordStruct const & end, CoordStruct const & point, unsigned color)
{
	TacticalClass * const view = TacticalClass::Instance; // 0x887324, slot 24 (+0x60); unchecked
	if (end.Z > point.Z) {
		view->DrawLineAZ(&end, &point, color, false);
	} else {
		view->DrawLineAZ(&point, &end, color, false);
	}
}

} // namespace

// gamemd 0x6F5EF0 TechnoClass::Draw_Quarter_Lines(CoordStruct const &, CoordStruct const &, unsigned) (?)
void TechnoClass::Draw_Quarter_Lines(CoordStruct const & from, CoordStruct const & to, unsigned color)
{
	// Both points are worked out before either line is drawn.
	CoordStruct const nearFrom = Quarter_Point(from, to);
	CoordStruct const nearTo = Quarter_Point(to, from);
	Draw_From_Higher(from, nearFrom, color);
	Draw_From_Higher(to, nearTo, color);
}

// gamemd 0x6F6030 TechnoClass::Draw_Quarter_Line(CoordStruct const &, CoordStruct const &, unsigned) (?)
void TechnoClass::Draw_Quarter_Line(CoordStruct const & from, CoordStruct const & to, unsigned color)
{
	// The point inline here (no constructor call); the same arithmetic.
	Draw_From_Higher(from, Quarter_Point(from, to), color);
}
