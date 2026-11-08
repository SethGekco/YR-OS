// VERIFIES 0x42D510 (CellStruct::operator+), VERIFIES 0x588C60
// (CellStruct::operator-), VERIFIES 0x50E470 (CellStruct::operator==),
// VERIFIES 0x487F20 (Point2D::operator-), VERIFIES 0x42D470
// (CellStruct::CellStruct(short, short)), VERIFIES 0x41C230 and
// VERIFIES 0x437090 (Vector3D<int>::Vector3D(int, int, int)),
// VERIFIES 0x45A130 (RectangleStruct::RectangleStruct(Point2D const &, int,
// int)) and VERIFIES 0x437F30 (RectangleStruct::TopLeft). Expected values
// worked out by hand from the pseudocode, including the 16-bit truncation.
#include "runtime/structures.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	CellStruct const a{3, 4};
	CellStruct const b{10, -2};
	CellStruct const sum = a + b;
	Check("add X", sum.X == 13);
	Check("add Y", sum.Y == 2);

	CellStruct const big{32767, 0};
	CellStruct const one{1, 0};
	Check("add wraps to 16 bits", (big + one).X == -32768);

	CellStruct const diff = CellStruct{5, 5} - CellStruct{7, 2};
	Check("sub X", diff.X == -2);
	Check("sub Y", diff.Y == 3);
	Check("sub wraps", (CellStruct{-32768, 0} - one).X == 32767);

	Check("equal", CellStruct{7, 9} == CellStruct{7, 9});
	Check("not equal X", !(CellStruct{7, 9} == CellStruct{8, 9}));
	Check("not equal Y", !(CellStruct{7, 9} == CellStruct{7, 8}));

	Point2D const p = Point2D{10, 20} - Point2D{3, 5};
	Check("point sub X", p.X == 7);
	Check("point sub Y", p.Y == 15);

	// The constructors store their arguments in order.
	CellStruct const cell(-7, 300);
	Check("cell constructor", cell.X == -7 && cell.Y == 300);
	Point2D const point(123456, -654321);
	Check("point constructor", point.X == 123456 && point.Y == -654321);
	CoordStruct const coord(256, -512, 1024);
	Check("coord constructor", coord.X == 256 && coord.Y == -512 && coord.Z == 1024);
	Vector3D<int> const vector(-1, 0, 2147483647);
	Check("vector3d constructor", vector.X == -1 && vector.Y == 0 && vector.Z == 2147483647);
	CellStruct zero{};
	CoordStruct zero3{};
	Check("value-initialized to zero", zero.X == 0 && zero.Y == 0 && zero3.X == 0 && zero3.Y == 0 && zero3.Z == 0);

	// RectangleStruct from a point and a size, and its top-left corner.
	RectangleStruct const rect(Point2D(5, -6), 70, 80);
	Check("rectangle from point: X Y", rect.X == 5 && rect.Y == -6);
	Check("rectangle from point: size", rect.Width == 70 && rect.Height == 80);
	RectangleStruct const bounds{11, 22, 33, 44};
	Point2D const corner = bounds.TopLeft();
	Check("top left", corner.X == 11 && corner.Y == 22);
	Check("top left of a negative corner", RectangleStruct(Point2D(-3, -4), 1, 1).TopLeft().X == -3
	    && RectangleStruct(Point2D(-3, -4), 1, 1).TopLeft().Y == -4);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
