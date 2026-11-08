// VERIFIES 0x42D510 (CellStruct::operator+), VERIFIES 0x588C60
// (CellStruct::operator-), VERIFIES 0x50E470 (CellStruct::operator==) and
// VERIFIES 0x487F20 (Point2D::operator-). Expected values worked out by
// hand from the pseudocode, including the 16-bit truncation.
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

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
