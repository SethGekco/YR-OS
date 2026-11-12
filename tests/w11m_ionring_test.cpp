// The ion blast's ring numbering (wave 11b, middle range).
// VERIFIES 0x53D8E0 (IonBlastClass::RingOffset)
// VERIFIES 0x53D960 (IonBlastClass::RingIndex)
//
// Expected values by hand from the disassembly: the first two rings
// written out, then the two functions checked as inverses over the 288
// numbers the drawing table (0xA9FAEC) is built from and beyond.
#include "ionblast/ionblastclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool OffsetIs(int index, int x, int y)
{
	Point2D result{77, 77};
	Point2D * const answer = IonBlastClass::RingOffset(&result, index);
	return answer == &result && result.X == x && result.Y == y;
}

void TestOffsets()
{
	// Ring 1: down the right side, along the bottom, up the left, along
	// the top.
	int const ring1[8][2] = {{1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}};
	for (int i = 0; i < 8; ++i) {
		Check("offset: ring 1", OffsetIs(i + 1, ring1[i][0], ring1[i][1]));
	}
	// Ring 2 starts at 9.
	Check("offset: 9", OffsetIs(9, 2, -2));
	Check("offset: 13", OffsetIs(13, 2, 2));
	Check("offset: 14", OffsetIs(14, 1, 2));
	Check("offset: 17", OffsetIs(17, -2, 2));
	Check("offset: 18", OffsetIs(18, -2, 1));
	Check("offset: 21", OffsetIs(21, -2, -2));
	Check("offset: 22", OffsetIs(22, -1, -2));
	Check("offset: 24", OffsetIs(24, 1, -2));
	// Ring 3 starts at 25.
	Check("offset: 25", OffsetIs(25, 3, -3));
	// Zero and below: the first branch of ring 1.
	Check("offset: 0", OffsetIs(0, 1, -2));
	Check("offset: -3", OffsetIs(-3, 1, -5));
}

void TestIndices()
{
	Check("index: the centre", IonBlastClass::RingIndex(0, 0) == 0);
	Check("index: (1, -1)", IonBlastClass::RingIndex(1, -1) == 1);
	Check("index: (0, -1)", IonBlastClass::RingIndex(0, -1) == 8);
	Check("index: (-1, 0)", IonBlastClass::RingIndex(-1, 0) == 6);
	Check("index: (2, -2)", IonBlastClass::RingIndex(2, -2) == 9);
	Check("index: (1, -2)", IonBlastClass::RingIndex(1, -2) == 24);
	Check("index: (-2, -2)", IonBlastClass::RingIndex(-2, -2) == 21);
	// Inverses over the table's numbers and further.
	bool inverse = true;
	for (int index = 1; index <= 2000 && inverse; ++index) {
		Point2D offset{0, 0};
		IonBlastClass::RingOffset(&offset, index);
		inverse = IonBlastClass::RingIndex(offset.X, offset.Y) == index;
	}
	Check("index: the inverse of RingOffset for 1..2000", inverse);
	// Every offset in the square of side 41 has its own number.
	bool covered = true;
	for (int y = -20; y <= 20 && covered; ++y) {
		for (int x = -20; x <= 20 && covered; ++x) {
			int const index = IonBlastClass::RingIndex(x, y);
			Point2D offset{0, 0};
			if (index != 0) {
				IonBlastClass::RingOffset(&offset, index);
			}
			covered = offset.X == x && offset.Y == y && index >= 0 && index < 41 * 41;
		}
	}
	Check("index: RingOffset undoes it over a square", covered);
}

} // namespace

int main()
{
	TestOffsets();
	TestIndices();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
