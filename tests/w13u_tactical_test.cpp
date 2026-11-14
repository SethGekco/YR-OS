// TacticalClass::LeptonsToPixels (wave 13b, upper range) on the wave 10a
// world's view. Expected values by hand from the disassembly of 0x6D62E0
// (checked against a small Python model of the same integer steps):
// *px = ((x * 60) / 2 + (-y * 60) / 2) / 256 + 0x3C00 and
// *py = ((x * 30) / 2 + (y * 30) / 2) / 256, every division toward zero.
// TacticalClass::ProjectLeptons (0x6D1EB0), by hand: the same sums without
// the division by 256 and the offset: 30 * (x - y), 15 * (x + y).
// VERIFIES 0x6D62E0
// VERIFIES 0x6D1EB0
#include "w10a_world.h"

#include "tactical/tacticalclass.h"

#include <cstdio>

using namespace W10a;

namespace {

bool Pixels(int x, int y, int expectedX, int expectedY)
{
	int px = -1;
	int py = -1;
	TacticalClass::Instance->LeptonsToPixels(x, y, &px, &py);
	if (px != expectedX || py != expectedY) {
		std::printf("  (%d, %d) -> (%d, %d), expected (%d, %d)\n", x, y, px, py, expectedX, expectedY);
		return false;
	}
	return true;
}

bool Projected(int x, int y, int expectedX, int expectedY)
{
	Point2D point{-1, -1};
	Point2D * const result = TacticalClass::ProjectLeptons(&point, x, y);
	if (result != &point || point.X != expectedX || point.Y != expectedY) {
		std::printf("  project (%d, %d) -> (%d, %d), expected (%d, %d)\n", x, y, point.X, point.Y, expectedX, expectedY);
		return false;
	}
	return true;
}

} // namespace

int main()
{
	static World world;
	Check("origin", Pixels(0, 0, 0x3C00, 0));
	// One cell along X: 30 right and 15 down; along Y: 30 left, 15 down.
	Check("one cell X", Pixels(256, 0, 0x3C00 + 30, 15));
	Check("one cell Y", Pixels(0, 256, 0x3C00 - 30, 15));
	Check("a cell centre", Pixels(5 * 256 + 128, 6 * 256 + 128, 0x3C00 - 30, 180));
	// (1 * 60) / 2 = 30, (-0) = 0: 30 / 256 = 0; (1 * 30) / 2 = 15 / 256 = 0.
	Check("one lepton", Pixels(1, 0, 0x3C00, 0));
	// Halves toward zero on their own: x = 1, y = 1: 30 + (-30) = 0; and
	// (30 / 2 = 15) twice: 30 / 256 = 0.
	Check("halves", Pixels(1, 1, 0x3C00, 0));
	// Odd products halve toward zero: x = 3 (x * 30 = 90, 45), y = -3
	// ((-3 * 30) / 2 = -45): py = 0; px: 90 + 90 = 180 -> 0.
	Check("odd", Pixels(3, -3, 0x3C00, 0));
	// Negative sums divide toward zero: x = -300: px = -9000 / 256 = -35
	// (not -36), py = -4500 / 256 = -17 (not -18).
	Check("negative X", Pixels(-300, 0, 0x3C00 - 35, -17));
	Check("negative Y", Pixels(0, -300, 0x3C00 + 35, -17));
	// A large position: x = 30000, y = 1000: px = (900000 - 30000) / 256
	// = 3398 (3398.4); py = (450000 + 15000) / 256 = 1816 (1816.4).
	Check("large", Pixels(30000, 1000, 0x3C00 + 3398, 1816));

	Check("project: origin", Projected(0, 0, 0, 0));
	Check("project: one cell X", Projected(256, 0, 7680, 3840));
	Check("project: one cell Y", Projected(0, 256, -7680, 3840));
	Check("project: one lepton each", Projected(1, 1, 0, 30));
	Check("project: odd and negative", Projected(3, -5, 240, -30));
	Check("project: a cell centre", Projected(5 * 256 + 128, 6 * 256 + 128, -7680, 15 * 3072));
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
