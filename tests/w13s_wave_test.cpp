// WaveClass's helpers (wave 13a, surface pass): the two ripple shaders, the
// pixel offsets, the cell list and the point between two points.
// VERIFIES 0x75EDF0
// VERIFIES 0x760190
// VERIFIES 0x75F140
// VERIFIES 0x75F4C0
// VERIFIES 0x75F5C0
// VERIFIES 0x763330
//
// Expected values by hand from the disassembly (5:6:5 shifts: red 11/3,
// green 5/2, blue 0/3), with the tables MakeTables fills: DistanceTable[4][3]
// is 5, SineTable[5] 7, SlowSineTable[5] 6, SlowSineTable[16] 12.
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "wave/waveclass.h"

#include <cstdio>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

struct TestWave : WaveClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

// A surface that only answers its pitch.
struct PitchSurface : Surface
{
	explicit PitchSurface(int pitch) : Surface(0, 0), Pitch(pitch) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return Pitch; }
	int Pitch;
};

unsigned short Pixel(int red, int green, int blue)
{
	return static_cast<unsigned short>((red << 11) | (green << 5) | blue);
}

void Shaders()
{
	TestWave wave;
	wave.WaveStartMiddle = Point2D{10, 0};
	wave.WaveEC = 0;
	for (int & offset : wave.ColorData) {
		offset = 0;
	}
	wave.ColorData[6] = 2;
	wave.ColorData[7] = 2;
	wave.ColorData[9] = -1;

	// (13, 0) on row 4: |13 - 10 - 0| = 3, distance 5, SineTable[5] = 7:
	// the pixel two words on (red 80, green 80, blue 240 as bytes) with
	// green and blue raised by 166 / 256: green 131, blue 255; red kept.
	unsigned short words[4] = {0, 0, 0, Pixel(10, 20, 30)};
	wave.ShadeSonicPixel(13, 0, 4, &words[1]);
	CheckIs("sonic: shaded", words[1], Pixel(10, 32, 31));
	CheckIs("sonic: the source untouched", words[3], Pixel(10, 20, 30));

	// Library Delta 4 (Phobos 0.4): the same inside the tables; past them
	// (row 400, 300 across: distance 500, beyond the sine table too) the
	// tables' sums: sin(62.5) * 12 + 0.49 = -3.42, size 3, RadiusTable[3]
	// = 134 on the pixel itself (ColorData[3] 0): green 80 + 41 = 121,
	// blue 240 + 125 cut to 255.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	words[1] = 0;
	wave.ShadeSonicPixel(13, 0, 4, &words[1]);
	CheckIs("delta4 sonic: shaded as before", words[1], Pixel(10, 32, 31));
	CheckIs("delta4 sonic size: in the tables", Library::Delta4::Sonic_Size(&wave, 13, 0, 4), 7);
	CheckIs("delta4 sonic size: past the tables", Library::Delta4::Sonic_Size(&wave, 310, 0, 400), 3);
	unsigned short far[1] = {Pixel(10, 20, 30)};
	wave.ShadeSonicPixel(310, 0, 400, &far[0]);
	CheckIs("delta4 sonic: shaded past the tables", far[0], Pixel(10, 30, 31));
	// The sine past its end inside the distance table: distance 5 plus a
	// phase of 600: sin(75.625) * 12 + 0.49 = 3.19, size 3.
	wave.WaveEC = 600;
	CheckIs("delta4 sonic size: the phase past the sine table", Library::Delta4::Sonic_Size(&wave, 13, 0, 4), 3);
	wave.WaveEC = 0;
	Library::Clear();

	// The magnetron's: SlowSineTable[5] = 6, RadiusTable[6] = 158: blue
	// 240 + 592 cut to 255, red 80 + 24 = 104, green kept.
	words[1] = 0;
	wave.ShadeMagneticPixel(13, 0, 4, &words[1]);
	CheckIs("magnetic: shaded", words[1], Pixel(13, 20, 31));

	// SlowSineTable[16] = 12 is cut to 9 (RadiusTable[9] = 182,
	// ColorData[9] = -1): blue 16 + 45 = 61, red 32 + 11 = 43, green 32.
	wave.WaveEC = 11;
	words[0] = Pixel(4, 8, 2);
	wave.ShadeMagneticPixel(13, 0, 4, &words[1]);
	CheckIs("magnetic: cut to 9", words[1], Pixel(5, 8, 7));
}

void Offsets()
{
	TestWave wave;
	Surface * const saved = DSurface::Temp;
	PitchSurface surface(201); // halved with sar: 100
	DSurface::Temp = &surface;
	wave.FacingIndex = 3;
	wave.ColorData[13] = 77;
	wave.ColorData[0] = 5;
	wave.SetPixelOffsets();
	int const pitches[8] = {-100, -99, 1, 101, 100, 99, -1, -101};
	bool same = true;
	for (int i = 0; i < 8; ++i) {
		same = same && wave.PitchData[i] == pitches[i];
	}
	Check("offsets: neighbours", same);
	int const colors[14] = {0, 0, 101, 101, 101, 101, 101, 202, 202, 202, 303, 303, 303, 77};
	same = true;
	for (int i = 0; i < 14; ++i) {
		same = same && wave.ColorData[i] == colors[i];
	}
	Check("offsets: ripple", same);
	DSurface::Temp = saved;
}

void Cells()
{
	MapClass & map = MapClass::Instance;
	CellClass ** const savedItems = map.Cells.Items;
	std::vector<CellClass *> items(0x40000, nullptr);
	static char places[2];
	CellClass * const first = reinterpret_cast<CellClass *>(&places[0]);
	items[5 * 0x200 + 3] = first;
	map.Cells.Items = items.data();
	{
		TestWave wave;
		wave.AddCell(CellStruct{3, 5});
		Check("cells: added", wave.Cells.Count == 1 && wave.Cells.Items[0] == first);
		wave.AddCell(CellStruct{3, 5});
		Check("cells: not twice", wave.Cells.Count == 1);
		// No cell there: the map's InvalidCell stands in.
		wave.AddCell(CellStruct{4, 5});
		Check("cells: the invalid cell", wave.Cells.Count == 2 && wave.Cells.Items[1] == &MapClass::InvalidCell);
		// A full list on storage not its own cannot grow.
		CellClass * lent[2] = {nullptr, nullptr};
		wave.Cells.Clear();
		wave.Cells.Items = lent;
		wave.Cells.Capacity = 1;
		wave.Cells.Count = 1;
		wave.Cells.IsAllocated = false;
		lent[0] = first;
		items[5 * 0x200 + 6] = reinterpret_cast<CellClass *>(&places[1]);
		wave.AddCell(CellStruct{6, 5});
		Check("cells: full", wave.Cells.Count == 1);
		wave.Cells.Items = nullptr;
		wave.Cells.Capacity = 0;
		wave.Cells.Count = 0;
	}
	map.Cells.Items = savedItems;
}

void Lerp()
{
	Point2D result{9, 9};
	Point2D const from{0, 0};
	Point2D const to{10, -7};
	Check("lerp: answer", LerpPoint(&result, &from, &to, 0.25f) == &result);
	// 2.5 and -1.75, truncated.
	Check("lerp: quarter", result.X == 2 && result.Y == -1);
	Point2D const a{3, 3};
	Point2D const b{7, 9};
	LerpPoint(&result, &a, &b, 0.5f);
	Check("lerp: half", result.X == 5 && result.Y == 6);
	// 100 * 0.1f is 10.0000001...: 10.
	Point2D const c{100, 0};
	LerpPoint(&result, &from, &c, 0.1f);
	Check("lerp: tenth", result.X == 10 && result.Y == 0);
}

} // namespace

int main()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	WaveClass::MakeTables();

	Shaders();
	Offsets();
	Cells();
	Lerp();

	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_wave_test: all passed\n");
	return 0;
}
