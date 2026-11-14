// EBolt::Draw (wave 15b, lower range): the lines a Tesla bolt is drawn
// with on DSurface::Composite. Expected values by hand from the
// disassembly, checked with a small Python model of the halving (the parts
// of the disabled-generator bolt and the line counts); random-dependent
// values are replayed from a captured Randomizer twin. The screen points
// and depths of the expected ends go through the converted
// TacticalClass::CoordsToClient and AdjustForZ (pinned by their own
// tests); HeightToPixelFactor 1.0 makes each depth show its end's height
// exactly.
// VERIFIES 0x4C1F20
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "ebolt/ebolt.h"
#include "graphics/surface.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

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

struct Line
{
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Color;
	unsigned StartDepth;
	unsigned EndDepth;
	bool WriteDepth;
};

// A surface that keeps every coloured line asked of it.
struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startDepth, unsigned endDepth, bool writeDepth) override
	{
		Lines.push_back(Line{clip, *start, *end, color, startDepth, endDepth, writeDepth});
		return true;
	}
	std::vector<Line> Lines;
};

Point2D Screen(CoordStruct const & coords)
{
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

unsigned Depth(int lift, int height)
{
	return static_cast<unsigned>(lift - TacticalClass::AdjustForZ(height) - 2);
}

// One part as the bolt should draw it: three points at each end (middle
// line, side lines), the end toward the source first, and the two lifts.
struct Part
{
	CoordStruct Back[3];
	CoordStruct Front[3];
	int BackLift;
	int FrontLift;
};

// The part's three lines from `first`: the two side lines in `color`, the
// middle line in `middleColor`, each from back to front, cut to the view,
// the depth not written.
bool Drew(std::vector<Line> const & lines, size_t first, Part const & part, unsigned color, unsigned middleColor)
{
	static int const order[3] = {1, 2, 0};
	for (int n = 0; n < 3; ++n) {
		if (first + n >= lines.size()) {
			return false;
		}
		Line const & line = lines[first + n];
		int const i = order[n];
		Point2D const start = Screen(part.Back[i]);
		Point2D const end = Screen(part.Front[i]);
		if (line.Clip != &DSurface::ViewBounds || line.WriteDepth || line.Start.X != start.X || line.Start.Y != start.Y
			|| line.End.X != end.X || line.End.Y != end.Y || line.Color != (n == 2 ? middleColor : color)
			|| line.StartDepth != Depth(part.BackLift, part.Back[i].Z)
			|| line.EndDepth != Depth(part.FrontLift, part.Front[i].Z)) {
			return false;
		}
	}
	return true;
}

Part Plain(CoordStruct back, CoordStruct front, int backLift, int frontLift)
{
	return Part{{back, back, back}, {front, front, front}, backLift, frontLift};
}

bool SameState(Randomizer const & a, Randomizer const & b)
{
	return a.Next1 == b.Next1 && a.Next2 == b.Next2 && a.Disabled == b.Disabled;
}

void TestDraw()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{0, 0};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 1.0;
	LineRecorder canvas;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &canvas;
	// The display palette: word i is 0x100 + i (16 bits, one shade).
	BSurface paletteScreen{1, 1, 2, nullptr};
	ConvertClass palette(BytePalette{}, BytePalette{}, &paletteScreen, 1, true);
	auto * const words = static_cast<unsigned short *>(palette.PaletteData);
	for (int i = 0; i < 256; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	ConvertClass * const savedPalette = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette;
	Randomizer const savedRandom = Randomizer::Global;
	Randomizer::Global = Randomizer(12345);
	std::vector<Line> & lines = canvas.Lines;

	EBolt bolt;
	bolt.unknown_18 = 7; // +0x18
	bolt.Random = 0;     // +0x1C

	// No length: nothing drawn, nothing drawn from the generator.
	{
		Randomizer const twin = Randomizer::Global;
		bolt.Draw(CoordStruct{1000, 500, 40}, CoordStruct{1000, 500, 40}, 10);
		Check("zero length: nothing", lines.empty() && SameState(Randomizer::Global, twin));
	}

	// 50 leptons (40 across, 30 up): one part, no halving, no draws. The
	// source end's depth is lifted by unknown_18 (7), the target's by 0.
	CoordStruct const from{512, 512, 200};
	CoordStruct const to{552, 512, 230};
	{
		Randomizer const twin = Randomizer::Global;
		bolt.Draw(from, to, 10);
		Check("short: three lines", lines.size() == 3);
		Check("short: side lines in colour 10, the middle in 15", Drew(lines, 0, Plain(from, to, 7, 0), 0x10A, 0x10F));
		Check("short: depths 7 - 200 - 2 and 0 - 230 - 2", lines.size() == 3
			&& lines[0].StartDepth == static_cast<unsigned>(-195) && lines[0].EndDepth == static_cast<unsigned>(-232));
		Check("short: no draws", SameState(Randomizer::Global, twin));
	}

	// An 8-bit display palette: a byte each (0x40 + i).
	{
		lines.clear();
		unsigned char bytes[256];
		for (int i = 0; i < 256; ++i) {
			bytes[i] = static_cast<unsigned char>(0x40 + i);
		}
		void * const savedData = palette.PaletteData;
		palette.BytesPerPixel = 1;
		palette.PaletteData = bytes;
		bolt.Draw(from, to, 5);
		Check("8-bit palette: bytes 5 and 15", lines.size() == 3 && Drew(lines, 0, Plain(from, to, 7, 0), 0x45, 0x4F));
		palette.BytesPerPixel = 2;
		palette.PaletteData = savedData;
	}

	// 120 leptons, Random 3: one halving. The spread is 120 * 23 >> 8 =
	// 10, the bend 120 * 102 >> 8 = 47. The point halfway (1060, 1000, 0)
	// moves by the waves: sin(3 pi / (7 + i)) * 10 truncated is 9, 9, 8, 8,
	// 7, 7 (the table's error, under 0.001, moves none across an integer),
	// so X by 8 + 9, Y by 7 + 9 and Z by (7 + 20 + 8) >> 1 = 17. Then the
	// middle line's point by -1, 0 or 1 times 20 (X, Y, Z; 120 is not past
	// 128), and, past the bend, each side line's point is it plus half a
	// draw in [-10, 10] (shifted). The middle lift is (0 + 7) >> 1 = 3.
	// The source half is drawn first.
	{
		lines.clear();
		bolt.Random = 3;
		Randomizer twin = Randomizer::Global;
		CoordStruct const source{1000, 1000, 0};
		CoordStruct const target{1120, 1000, 0};
		bolt.Draw(source, target, 10);
		CoordStruct middle[3];
		middle[0] = CoordStruct{1077, 1016, 17};
		middle[0].X += twin.RandomRanged(-1, 1) * 20;
		middle[0].Y += twin.RandomRanged(-1, 1) * 20;
		middle[0].Z += twin.RandomRanged(-1, 1) * 20;
		for (int side = 1; side < 3; ++side) {
			middle[side].X = middle[0].X + (twin.RandomRanged(-10, 10) >> 1);
			middle[side].Y = middle[0].Y + (twin.RandomRanged(-10, 10) >> 1);
			middle[side].Z = middle[0].Z + (twin.RandomRanged(-10, 10) >> 1);
		}
		Part const first{{source, source, source}, {middle[0], middle[1], middle[2]}, 7, 3};
		Part const second{{middle[0], middle[1], middle[2]}, {target, target, target}, 3, 0};
		Check("one halving: six lines", lines.size() == 6);
		Check("one halving: the source half", Drew(lines, 0, first, 0x10A, 0x10F));
		Check("one halving: the target half", Drew(lines, 3, second, 0x10A, 0x10F));
		Check("one halving: nine draws", SameState(Randomizer::Global, twin)
			&& Randomizer::Global.Random() == twin.Random());
		bolt.Random = 0;
	}

	// 300 leptons with every draw its minimum (Disabled) and Random 0 (no
	// waves): three halvings, eight parts, by hand. Spread 26, bend 119.
	// First point (150, 0, 0), lifted by 26: past 128 the middle point
	// moves by -26 to (124, -26, 0); past the bend the side points are it
	// plus -13. Halves of 150 (spread 13) do the same with -13 and -7; the
	// halves of 75 (spread 6) are not past 128 nor the bend: the middle
	// point moves by -12, the side points by -6 each. Lifts: unknown_18 8
	// at the source, halved toward the target's 0.
	{
		lines.clear();
		bolt.unknown_18 = 8;
		Randomizer::Global.Disabled = true;
		CoordStruct const s{0, 0, 0};
		CoordStruct const t{300, 0, 0};
		CoordStruct const m0[3] = {{124, -26, 0}, {111, -39, -13}, {111, -39, -13}};
		CoordStruct const m1[3] = {{49, -26, -13}, {42, -33, -20}, {42, -33, -20}};
		CoordStruct const m2[3] = {{12, -25, -19}, {15, -23, -16}, {15, -23, -16}};
		CoordStruct const m3[3] = {{74, -38, -19}, {70, -42, -23}, {70, -42, -23}};
		CoordStruct const m4[3] = {{199, -26, -13}, {192, -33, -20}, {192, -33, -20}};
		CoordStruct const m5[3] = {{149, -38, -19}, {145, -42, -23}, {145, -42, -23}};
		CoordStruct const m6[3] = {{237, -25, -19}, {240, -23, -16}, {240, -23, -16}};
		auto part = [](CoordStruct const * back, CoordStruct const * front, int backLift, int frontLift) {
			return Part{{back[0], back[1], back[2]}, {front[0], front[1], front[2]}, backLift, frontLift};
		};
		CoordStruct const source[3] = {s, s, s};
		CoordStruct const target[3] = {t, t, t};
		Part const parts[8] = {part(source, m2, 8, 7), part(m2, m1, 7, 6), part(m1, m3, 6, 5), part(m3, m0, 5, 4),
			part(m0, m5, 4, 3), part(m5, m4, 3, 2), part(m4, m6, 2, 1), part(m6, target, 1, 0)};
		bolt.Draw(s, t, 10);
		Check("halvings: 24 lines", lines.size() == 24);
		bool all = true;
		for (int i = 0; i < 8; ++i) {
			if (!Drew(lines, static_cast<size_t>(i) * 3, parts[i], 0x10A, 0x10F)) {
				std::printf("  part %d differs\n", i);
				all = false;
			}
		}
		Check("halvings: the parts from the source on", all);
		Randomizer::Global.Disabled = false;
		bolt.unknown_18 = 7;
	}

	// 20,000 leptons: eight halves kept at most. The first part is drawn
	// at 78 leptons without a ninth halving, every later one at 39: 511
	// parts (512 without the limit), 1,533 lines. The first line starts
	// at the source, the last ends at the target.
	{
		lines.clear();
		CoordStruct const s{0, 0, 0};
		CoordStruct const t{20000, 0, 0};
		bolt.Draw(s, t, 5);
		Check("long: 1,533 lines", lines.size() == 1533);
		bool colours = lines.size() == 1533;
		for (size_t i = 0; colours && i < lines.size(); ++i) {
			colours = lines[i].Color == (i % 3 == 2 ? 0x10Fu : 0x105u);
		}
		Check("long: the colours", colours);
		Point2D const start = Screen(s);
		Point2D const end = Screen(t);
		Check("long: from the source to the target", lines.size() == 1533 && lines[0].Start.X == start.X
			&& lines[0].Start.Y == start.Y && lines[0].StartDepth == Depth(7, 0) && lines[1532].End.X == end.X
			&& lines[1532].End.Y == end.Y && lines[1532].EndDepth == Depth(0, 0));
	}

	Randomizer::Global = savedRandom;
	ShapeButtonClass::PalettePal = savedPalette;
	DSurface::Composite = savedComposite;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
}

} // namespace

int main()
{
	TestDraw();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
