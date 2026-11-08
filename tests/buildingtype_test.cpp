// VERIFIES 0x45EC90 (BuildingTypeClass::GetFoundationWidth) and
// VERIFIES 0x45ECA0 (BuildingTypeClass::GetFoundationHeight). Expected values are
// the executable's tables at 0x8192B8 and 0x819310 (read from
// re/gamemd-spawn.exe), one entry per Foundation value.
#include "buildingtype/buildingtypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(Foundation shape, int width, int height)
{
	BuildingTypeClass type;
	type.Shape = shape;
	type.Bib = false;
	if (type.GetFoundationWidth() != width || type.GetFoundationHeight(false) != height
		|| type.GetFoundationHeight(true) != height) {
		std::printf("FAIL foundation %d: got %dx%d want %dx%d\n", static_cast<int>(shape),
			type.GetFoundationWidth(), type.GetFoundationHeight(false), width, height);
		++failures;
	}
	type.Bib = true;
	if (type.GetFoundationHeight(false) != height || type.GetFoundationHeight(true) != height + 1) {
		std::printf("FAIL foundation %d with bib: got %d/%d want %d/%d\n", static_cast<int>(shape),
			type.GetFoundationHeight(false), type.GetFoundationHeight(true), height, height + 1);
		++failures;
	}
}

} // namespace

int main()
{
	Check(Foundation::_1x1, 1, 1);
	Check(Foundation::_2x1, 2, 1);
	Check(Foundation::_1x2, 1, 2);
	Check(Foundation::_2x2, 2, 2);
	Check(Foundation::_2x3, 2, 3);
	Check(Foundation::_3x2, 3, 2);
	Check(Foundation::_3x3, 3, 3);
	Check(Foundation::_3x5, 3, 5);
	Check(Foundation::_4x2, 4, 2);
	Check(Foundation::_3x3Refinery, 3, 3);
	Check(Foundation::_1x3, 1, 3);
	Check(Foundation::_3x1, 3, 1);
	Check(Foundation::_4x3, 4, 3);
	Check(Foundation::_1x4, 1, 4);
	Check(Foundation::_1x5, 1, 5);
	Check(Foundation::_2x6, 2, 6);
	Check(Foundation::_2x5, 2, 5);
	Check(Foundation::_5x3, 5, 3);
	Check(Foundation::_4x4, 4, 4);
	Check(Foundation::_3x4, 3, 4);
	Check(Foundation::_6x4, 6, 4);
	Check(Foundation::_0x0, 0, 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
