// The radar's foundation pixels laid out for its scale (wave 14b, upper
// range).
// VERIFIES 0x6563B0
//
// Expected values from a small Python model of the disassembly: each side
// in pixels is cells * RadarSizeFactor + 0.5 truncated, at least 1 for one
// cell and 2 for more (the foundation tables at 0x8192B8 / 0x819310 read
// from the executable); the rows of a W x H diamond run from 0 to W + H -
// 2, row y from -y (y - 2H + 2 from y = H on) to y (2W - y - 2 from y = W
// on). At 1.25: one cell 1, two 3, three 4, four 5, five 6, six 8, none 2.
#include "radar/radarclass.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<std::pair<int, int>> Points(DynamicVectorClass<Point2D> const & pixels)
{
	std::vector<std::pair<int, int>> points;
	for (int i = 0; i < pixels.Count; ++i) {
		points.emplace_back(pixels.Items[i].X, pixels.Items[i].Y);
	}
	return points;
}

void Test()
{
	RadarClass & radar = RadarClass::Instance;
	// Something there before: cleared first.
	radar.FoundationTypePixels[3].AddItem(Point2D{77, 77});
	radar.RadarSizeFactor = 1.25f;
	radar.sub_6563B0();
	int const counts[22] = {1, 3, 3, 13, 18, 18, 25, 39, 23, 25, 4, 4, 32, 5, 6, 38, 28, 39, 41, 32, 68, 5};
	bool all = true;
	for (int shape = 0; shape < 22; ++shape) {
		all = all && radar.FoundationTypePixels[shape].Count == counts[shape];
	}
	Check("1.25: every shape's count", all);
	Check("1.25: 1 x 1 cells, one pixel", Points(radar.FoundationTypePixels[0]) == std::vector<std::pair<int, int>>{{0, 0}});
	Check("1.25: 2 x 1 cells (3 x 1 pixels), a line down to the right",
		Points(radar.FoundationTypePixels[1]) == std::vector<std::pair<int, int>>{{0, 0}, {1, 1}, {2, 2}});
	Check("1.25: 2 x 2 cells (3 x 3 pixels), the diamond row by row, the old pixel gone",
		Points(radar.FoundationTypePixels[3])
			== std::vector<std::pair<int, int>>{{0, 0}, {-1, 1}, {0, 1}, {1, 1}, {-2, 2}, {-1, 2}, {0, 2}, {1, 2}, {2, 2},
				{-1, 3}, {0, 3}, {1, 3}, {0, 4}});
	// The empty shape (0 x 0 cells) is 2 x 2 pixels.
	Check("1.25: no cells, 2 x 2 pixels",
		Points(radar.FoundationTypePixels[21]) == std::vector<std::pair<int, int>>{{0, 0}, {-1, 1}, {0, 1}, {1, 1}, {0, 2}});

	// Scale 0: the floors, 1 pixel for one cell, 2 for more.
	radar.RadarSizeFactor = 0.0f;
	radar.sub_6563B0();
	int const floors[22] = {1, 2, 2, 5, 5, 5, 5, 5, 5, 5, 2, 2, 5, 2, 2, 5, 5, 5, 5, 5, 5, 5};
	all = true;
	for (int shape = 0; shape < 22; ++shape) {
		all = all && radar.FoundationTypePixels[shape].Count == floors[shape];
	}
	Check("0: the floors", all);

	// NaN: no floor, _ftol's indefinite 0: no rows.
	radar.RadarSizeFactor = std::numeric_limits<float>::quiet_NaN();
	radar.sub_6563B0();
	all = true;
	for (int shape = 0; shape < 22; ++shape) {
		all = all && radar.FoundationTypePixels[shape].Count == 0;
	}
	Check("NaN: nothing", all);
	radar.RadarSizeFactor = 0.0f;
}

} // namespace

int main()
{
	Test();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
