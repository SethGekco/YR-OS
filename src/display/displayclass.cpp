#include "display/displayclass.h"

// gamemd 0x4A94F0 DisplayClass::FoundationBoundsSize(CellStruct &, CellStruct const * const)
void DisplayClass::FoundationBoundsSize(CellStruct * result, CellStruct const * foundation)
{
	// The extremes start at +/- 0x200 so that an empty list ends with a
	// negative extent, which the clamps below turn into 1.
	int minX = 0x200;
	int maxX = -0x200;
	int minY = 0x200;
	int maxY = -0x200;
	CellStruct size{0, 0};
	if (foundation != nullptr) {
		for (; foundation->X != 0x7FFF || foundation->Y != 0x7FFF; ++foundation) {
			int const x = foundation->X;
			int const y = foundation->Y;
			if (maxX <= x) {
				maxX = x;
			}
			if (x <= minX) {
				minX = x;
			}
			if (maxY <= y) {
				maxY = y;
			}
			if (y <= minY) {
				minY = y;
			}
		}
		size.X = 1;
		int const width = maxX - minX + 1;
		if (width > 0) {
			size.X = static_cast<short>(width);
		}
		size.Y = 1;
		int const height = maxY - minY + 1;
		if (height > 0) {
			size.Y = static_cast<short>(height);
		}
	}
	*result = size;
}
