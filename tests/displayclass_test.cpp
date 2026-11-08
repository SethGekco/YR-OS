// VERIFIES 0x4A94F0 (DisplayClass::FoundationBoundsSize). Expected values
// worked out by hand: the extent of the listed offsets plus one in each
// direction, at least 1 x 1 for an empty list, 0 x 0 for none.
#include "display/displayclass.h"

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

CellStruct const End{0x7FFF, 0x7FFF};

} // namespace

int main()
{
	CellStruct size{99, 99};

	CellStruct const square[] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, End};
	DisplayClass::FoundationBoundsSize(&size, square);
	Check("2 x 2", size == CellStruct{2, 2});

	CellStruct const row[] = {{0, 0}, {2, 0}, End};
	DisplayClass::FoundationBoundsSize(&size, row);
	Check("gaps count: 3 x 1", size == CellStruct{3, 1});

	CellStruct const around[] = {{-1, -1}, {1, 1}, End};
	DisplayClass::FoundationBoundsSize(&size, around);
	Check("negative offsets: 3 x 3", size == CellStruct{3, 3});

	CellStruct const single[] = {{5, -3}, End};
	DisplayClass::FoundationBoundsSize(&size, single);
	Check("one cell anywhere: 1 x 1", size == CellStruct{1, 1});

	CellStruct const empty[] = {End};
	DisplayClass::FoundationBoundsSize(&size, empty);
	Check("empty list: 1 x 1", size == CellStruct{1, 1});

	DisplayClass::FoundationBoundsSize(&size, nullptr);
	Check("no list: 0 x 0", size == CellStruct{0, 0});

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
