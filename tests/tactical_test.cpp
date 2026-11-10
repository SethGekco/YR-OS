// VERIFIES 0x6D20E0
// VERIFIES 0x6D1F10
// VERIFIES 0x6D2140
// VERIFIES 0x6D2070
// VERIFIES 0x6D2280
// VERIFIES 0x6D20E0 (TacticalClass::AdjustForZ), 0x6D1F10 (CoordsToScreen),
// 0x6D2140 (CoordsToClient), 0x6D2070 (ApplyMatrix_Pixel), 0x6D2280
// (ClientToCoords). Expected values worked out by hand from the pseudocode;
// the height factor is set to 0.125 and the matrices hold powers of two so
// every float result is exact.
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>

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
	// A static: zeroed before its constructor runs (it has virtual slots,
	// so it is not wiped afterwards).
	static TacticalClass tactical;

	// AdjustForZ with 1/8 pixel per lepton.
	TacticalClass::HeightToPixelFactor = 0.125;
	Check("height 0", TacticalClass::AdjustForZ(0) == 0);
	Check("height 8", TacticalClass::AdjustForZ(8) == 1);
	Check("height 12 rounds half up", TacticalClass::AdjustForZ(12) == 2);  // 1.5 + 0.5
	Check("height 11 truncates", TacticalClass::AdjustForZ(11) == 1);      // 1.375 + 0.5
	Check("height 728 gets the extra pixel", TacticalClass::AdjustForZ(728) == 92);  // 91 + 1 + 0.5
	Check("height 727", TacticalClass::AdjustForZ(727) == 91);  // 90.875 + 0.5 = 91.375
	Check("negative height", TacticalClass::AdjustForZ(-16) == -1);  // -2 + 0.5 = -1.5 -> -1

	// CoordsToScreen: one cell along X is 30 pixels right and 15 down.
	TacticalClass::HeightToPixelFactor = 0.0;
	Point2D screen{};
	CoordStruct cell{256, 0, 0};
	tactical.CoordsToScreen(&screen, &cell);
	Check("one cell along X", screen.X == 30 && screen.Y == 15);
	cell = CoordStruct{0, 256, 0};
	tactical.CoordsToScreen(&screen, &cell);
	Check("one cell along Y", screen.X == -30 && screen.Y == 15);
	cell = CoordStruct{256, 256, 0};
	tactical.CoordsToScreen(&screen, &cell);
	Check("one cell along both", screen.X == 0 && screen.Y == 30);
	cell = CoordStruct{-1, 0, 0};
	tactical.CoordsToScreen(&screen, &cell);
	Check("a lepton back rounds toward zero", screen.X == 0 && screen.Y == 0);
	cell = CoordStruct{-256, 0, 0};
	tactical.CoordsToScreen(&screen, &cell);
	Check("one cell back", screen.X == -30 && screen.Y == -15);
	cell = CoordStruct{-255, 0, 0};
	tactical.CoordsToScreen(&screen, &cell);
	// -255 * 60 / 2 = -7650 -> toward zero / 256 = -29; -255 * 30 / 2 = -3825 -> -14.
	Check("almost a cell back", screen.X == -29 && screen.Y == -14);
	TacticalClass::HeightToPixelFactor = 0.125;
	cell = CoordStruct{256, 0, 8};
	tactical.CoordsToScreen(&screen, &cell);
	Check("height lifts the point", screen.X == 30 && screen.Y == 14);
	TacticalClass::HeightToPixelFactor = 0.0;

	// CoordsToClient against an 800x600 view scrolled to (10, 5).
	tactical.TacticalPos = Point2D{10, 5};
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
	Point2D client{};
	cell = CoordStruct{256, 0, 0};
	Check("visible", tactical.CoordsToClient(&cell, &client) && client.X == 20 && client.Y == 10);
	cell = CoordStruct{256 * 100, 0, 0};  // 3000 - 10 right
	Check("far right", !tactical.CoordsToClient(&cell, &client) && client.X == 2990);
	cell = CoordStruct{0, 256 * 4, 0};  // -120 - 10, 60 - 5
	Check("within the left margin", tactical.CoordsToClient(&cell, &client) && client.X == -130 && client.Y == 55);
	cell = CoordStruct{0, 256 * 20, 0};  // -600 - 10
	Check("beyond the left margin", !tactical.CoordsToClient(&cell, &client));
	cell = CoordStruct{256 * 30, 256 * 30, 0};  // 0 - 10, 900 - 5
	Check("below the bottom margin", !tactical.CoordsToClient(&cell, &client) && client.Y == 895);
	cell = CoordStruct{-256 * 12, 0, 0};  // -360 - 10, -180 - 5
	Check("beyond the left and top margins", !tactical.CoordsToClient(&cell, &client));
	cell = CoordStruct{256 * 38, 256 * 2, 0};  // 1140 - 10 - 60, 600 - 5
	Check("at the right margin", tactical.CoordsToClient(&cell, &client) && client.X == 1070 && client.Y == 595);

	// ApplyMatrix_Pixel / ClientToCoords through the view's matrix: a scale
	// of 2 on X and 0.5 on Y plus a translation of (5, 7).
	Matrix3D & m = tactical.IsoTransformMatrix;
	std::memset(&m, 0, sizeof(m));
	m.row[0][0] = 2.0f;
	m.row[0][3] = 5.0f;
	m.row[1][1] = 0.5f;
	m.row[1][3] = 7.0f;
	m.row[2][2] = 1.0f;
	Point2D offset{3, 5};
	Point2D pixel{};
	tactical.ApplyMatrix_Pixel(&pixel, &offset);
	Check("matrix applied", pixel.X == 11 && pixel.Y == 9);  // 2*3+5, 0.5*5+7 = 9.5 -> 9
	offset = Point2D{-4, -3};
	tactical.ApplyMatrix_Pixel(&pixel, &offset);
	Check("matrix applied, negative", pixel.X == -3 && pixel.Y == 5);  // -8+5, -1.5+7 = 5.5 -> 5

	TacticalClass::OffViewCoords = CoordStruct{-1, -2, -3};
	CoordStruct coords{9, 9, 9};
	Check("client to coords returns its argument", tactical.ClientToCoords(&coords, Point2D{100, 50}) == &coords);
	// (100 + 10) * 2 + 5, (50 + 5) * 0.5 + 7 = 34.5 -> 34, Z 0.
	Check("client to coords", coords.X == 225 && coords.Y == 34 && coords.Z == 0);
	tactical.ClientToCoords(&coords, Point2D{800, 50});
	Check("right of the view", coords.X == -1 && coords.Y == -2 && coords.Z == -3);
	tactical.ClientToCoords(&coords, Point2D{100, 600});
	Check("below the view", coords.X == -1 && coords.Y == -2 && coords.Z == -3);
	tactical.ClientToCoords(&coords, Point2D{-50, -50});
	Check("left and above are not checked", coords.X == (-50 + 10) * 2 + 5 && coords.Y == -15);  // (-45) * 0.5 + 7 = -15.5 -> -15
	TacticalClass::view_bound.Y = 100;
	tactical.ClientToCoords(&coords, Point2D{100, 650});
	Check("the view's Y adds to its bottom test", coords.Z == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
