// Four bodies of the plain data types (wave 27, batch b05). Expected values
// by hand from the disassembly; the lengths from a small Python model of
// the table root (below):
// - 0x43A0B0, Vector3D<int>::Vector3D(int, int, int): the first argument
//   to +0x00, the second to +0x04, the third to +0x08 (the float callers,
//   BulletClass::Update and the particles, use the same three word
//   stores).
// - 0x459F60, CoordStruct::operator==: X, then Y, then Z compared as
//   words; 1 when all three are equal, else 0.
// - 0x487EE0, RectangleStruct::operator-(Point2D const &): a hidden result
//   of this X minus the point's X, this Y minus the point's Y, this Width
//   and this Height (the size is not moved).
// - 0x4C1B50, Point2D::Magnitude: x * x + y * y on the x87, through
//   Math::sqrt (0x4CAC40) and _ftol. Math::sqrt narrows to a float (chop)
//   and answers a table entry for the top 13 mantissa bits, so 1400
//   comes out 1399.977 and truncates to 1399. Python model
//   (/tmp/w27b05_sqrt.py at writing): entry i = isqrt(m << 23) - 2^23 for
//   m = 2^23 + 1024 i (i < 8192, else twice 2^23 + 1024 (i - 8192)),
//   exponent halved, result truncated: (3, 4) 5, (1400, 0) 1399, (4097,
//   0) 4096, (513, 0) 512, (1, 1) 1, (100, 100) 141, (-30000, 40000)
//   49998, (19, 6) 19, (0, 0) 0.
#include "core/basicstructures.h"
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

// VERIFIES 0x43A0B0
void TestVectorConstructor()
{
	Vector3D<int> const ints(-7, 123456, 2147483647);
	Check("Vector3D<int>: first to X", ints.X == -7);
	Check("Vector3D<int>: second to Y", ints.Y == 123456);
	Check("Vector3D<int>: third to Z", ints.Z == 2147483647);
	// The same three word stores serve the float callers.
	Vector3D<float> const floats(1.5f, -2.25f, 3.0e9f);
	Check("Vector3D<float>: in order", floats.X == 1.5f && floats.Y == -2.25f && floats.Z == 3.0e9f);
}

// VERIFIES 0x459F60
void TestCoordEquality()
{
	CoordStruct const here{256, -512, 1024};
	Check("equal coordinates", here == CoordStruct{256, -512, 1024});
	Check("X differs", !(here == CoordStruct{257, -512, 1024}));
	Check("Y differs", !(here == CoordStruct{256, -511, 1024}));
	Check("Z differs", !(here == CoordStruct{256, -512, 1023}));
	Check("only Z equal", !(here == CoordStruct{0, 0, 1024}));
	Check("zero against zero", CoordStruct{0, 0, 0} == CoordStruct{0, 0, 0});
	Check("the words, not their magnitude", !(CoordStruct{-1, 0, 0} == CoordStruct{1, 0, 0}));
}

// VERIFIES 0x487EE0
void TestRectangleMinusPoint()
{
	RectangleStruct const rectangle{10, 20, 30, 40};
	RectangleStruct const moved = rectangle - Point2D{3, -5};
	Check("rectangle - point: X", moved.X == 7);
	Check("rectangle - point: Y", moved.Y == 25);
	Check("rectangle - point: the width kept", moved.Width == 30);
	Check("rectangle - point: the height kept", moved.Height == 40);
	RectangleStruct const back = RectangleStruct{-100, 0, -1, 0} - Point2D{-100, 600};
	Check("rectangle - point: to zero and below", back.X == 0 && back.Y == -600 && back.Width == -1
		&& back.Height == 0);
	Check("the rectangle itself unchanged", rectangle.X == 10 && rectangle.Y == 20);
}

struct Length
{
	int X;
	int Y;
	int Expected;
	char const * What;
};

// VERIFIES 0x4C1B50
void TestMagnitude()
{
	Length const table[] = {
		{3, 4, 5, "3-4-5"},
		{-3, -4, 5, "negative sides square the same"},
		{0, 0, 0, "zero (sqrt answers 0)"},
		{1400, 0, 1399, "1400 is 1399.977 by the table root"},
		{0, -1400, 1399, "the same along Y"},
		{4097, 0, 4096, "4097 narrowed to a float first"},
		{513, 0, 512, "513 is 512.999"},
		{1, 1, 1, "the root of 2 truncated"},
		{100, 100, 141, "100, 100"},
		{-30000, 40000, 49998, "50000 is 49998.05"},
		{19, 6, 19, "19.92 truncated"},
		{2, 0, 2, "an exact table entry"},
	};
	for (Length const & row : table) {
		int const got = Magnitude(Point2D{row.X, row.Y});
		if (got != row.Expected) {
			std::printf("  Magnitude(%d, %d) = %d, expected %d\n", row.X, row.Y, got, row.Expected);
		}
		Check(row.What, got == row.Expected);
	}
}

} // namespace

int main()
{
	TestVectorConstructor();
	TestCoordEquality();
	TestRectangleMinusPoint();
	TestMagnitude();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
