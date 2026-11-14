// Small helpers converted from seams in wave 14a: CellStruct's operator!=,
// the big-number setter of the public-key cipher and the facing between
// two positions. Expected values by hand from the disassembly (the
// facings: atan2 of the four axes is 0, +-pi/2 as a float and pi, less
// pi/2, times -32767 / pi, truncated: east 16383.5, south 32767.0005 (the
// float pi/2 is 4.4e-8 above the double's), west -16383.5, north
// -0.0005).
// VERIFIES 0x5AC370
// VERIFIES 0x5C6940
// VERIFIES 0x4265B0
#include "runtime/pkey.h"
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

void TestCellNotEqual()
{
	CellStruct const a{3, 7};
	Check("!=: the same cell", !(a != CellStruct{3, 7}));
	Check("!=: X differs", a != CellStruct{4, 7});
	Check("!=: Y differs", a != CellStruct{3, -7});
	Check("!=: both differ", a != CellStruct{7, 3});
	Check("!=: 16-bit compare", CellStruct{-1, 0} != CellStruct{0x7FFF, 0});
}

void TestSetNumber()
{
	unsigned int number[6] = {1, 2, 3, 4, 5, 6};
	SetNumber(number, 0xDEADBEEF, 4);
	Check("set: the first dword the value, the rest of the precision zero", number[0] == 0xDEADBEEF
		&& number[1] == 0 && number[2] == 0 && number[3] == 0);
	Check("set: beyond the precision untouched", number[4] == 5 && number[5] == 6);
	SetNumber(number, 0, 1);
	Check("set: one dword", number[0] == 0 && number[4] == 5);
}

unsigned short Facing(CoordStruct const & from, CoordStruct const & to)
{
	DirStruct result{0x1234, 0x5678};
	DirStruct * const answer = Direction_Between(&result, from, to);
	if (answer != &result || result.Padding != 0x5678) {
		std::printf("FAIL facing: the result answered, Padding left\n");
		++failures;
	}
	return result.Raw;
}

void TestDirection()
{
	CoordStruct const here{1408, 1408, 600};
	Check("facing: east", Facing(here, CoordStruct{2432, 1408, 0}) == 0x3FFF);
	Check("facing: north (Y less)", Facing(here, CoordStruct{1408, 384, 0}) == 0x0000);
	Check("facing: south", Facing(here, CoordStruct{1408, 2432, 0}) == 0x7FFF);
	Check("facing: west, -16383", Facing(here, CoordStruct{384, 1408, 0}) == 0xC001);
	Check("facing: the same X and Y, east", Facing(here, CoordStruct{1408, 1408, 9999}) == 0x3FFF);
	Check("facing: the height not read", Facing(here, CoordStruct{2432, 1408, -500}) == 0x3FFF);
}

} // namespace

int main()
{
	TestCellNotEqual();
	TestSetNumber();
	TestDirection();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
