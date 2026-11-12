// The plain surfaces' two copy slots and two line slots (wave 12b, upper
// range).
// VERIFIES 0x7BBB90
// VERIFIES 0x7BBCF0
// VERIFIES 0x7BAB90
// VERIFIES 0x7BA8C0
//
// Expected values by hand from the disassembly: real BSurfaces copied
// through the converted Drawing::BlitClip and Drawing::BitBlit (verified
// elsewhere), with no depth or alpha buffer.
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"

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

unsigned short * Words(BSurface & surface)
{
	return static_cast<unsigned short *>(surface.Buffer.Block);
}

unsigned char * Bytes(BSurface & surface)
{
	return static_cast<unsigned char *>(surface.Buffer.Block);
}

// The source: 4 x 3 words, pixel (x, y) = 0x100 * (y + 1) + x + 1, but
// (1, 0) and (2, 1) are 0 (transparent).
void FillSource(BSurface & source)
{
	for (int y = 0; y < 3; ++y) {
		for (int x = 0; x < 4; ++x) {
			Words(source)[y * 4 + x] = static_cast<unsigned short>(0x100 * (y + 1) + x + 1);
		}
	}
	Words(source)[1] = 0;
	Words(source)[4 + 2] = 0;
}

void Clear(BSurface & dest, unsigned short value)
{
	for (int i = 0; i < dest.Width * dest.Height; ++i) {
		Words(dest)[i] = value;
	}
}

unsigned short At(BSurface & surface, int x, int y)
{
	return Words(surface)[y * surface.Width + x];
}

void TestCopyFromPart()
{
	BSurface dest(8, 4, 2, nullptr);
	BSurface source(4, 3, 2, nullptr);
	FillSource(source);

	// The block (0, 0)-(2, 1) of the source to (2, 1) of the dest, plain.
	Clear(dest, 0xEEEE);
	RectangleStruct const to{2, 1, 3, 2};
	RectangleStruct const from{0, 0, 3, 2};
	Check("part: true", dest.CopyFromPart(&to, &source, &from, false, false));
	Check("part: the block, zeros too", At(dest, 2, 1) == 0x101 && At(dest, 3, 1) == 0 && At(dest, 4, 1) == 0x103
		&& At(dest, 2, 2) == 0x201 && At(dest, 3, 2) == 0x202 && At(dest, 4, 2) == 0);
	Check("part: nothing around it", At(dest, 1, 1) == 0xEEEE && At(dest, 5, 1) == 0xEEEE && At(dest, 2, 0) == 0xEEEE
		&& At(dest, 2, 3) == 0xEEEE);

	// Transparent: the zero pixels leave the dest.
	Clear(dest, 0xEEEE);
	Check("part: transparent, true", dest.CopyFromPart(&to, &source, &from, true, false));
	Check("part: transparent, zeros skipped", At(dest, 2, 1) == 0x101 && At(dest, 3, 1) == 0xEEEE
		&& At(dest, 4, 2) == 0xEEEE && At(dest, 3, 2) == 0x202);

	// Off the dest's right edge: cut to the two columns left, from both.
	Clear(dest, 0xEEEE);
	RectangleStruct const edge{6, 0, 4, 1};
	RectangleStruct const whole{0, 2, 4, 1};
	Check("part: cut at the right edge", dest.CopyFromPart(&edge, &source, &whole, false, false)
		&& At(dest, 6, 0) == 0x301 && At(dest, 7, 0) == 0x302 && At(dest, 5, 0) == 0xEEEE);

	// Nothing left: false, nothing copied.
	Clear(dest, 0xEEEE);
	RectangleStruct const away{9, 0, 2, 2};
	Check("part: nothing left, false", !dest.CopyFromPart(&away, &source, &from, false, false)
		&& At(dest, 7, 0) == 0xEEEE);

	// A one-byte surface takes the byte copiers.
	BSurface narrow(6, 2, 1, nullptr);
	BSurface bytes(3, 1, 1, nullptr);
	for (int i = 0; i < 12; ++i) {
		Bytes(narrow)[i] = 0x77;
	}
	Bytes(bytes)[0] = 5;
	Bytes(bytes)[1] = 0;
	Bytes(bytes)[2] = 7;
	RectangleStruct const row{1, 1, 3, 1};
	RectangleStruct const all{0, 0, 3, 1};
	Check("part: bytes, transparent", narrow.CopyFromPart(&row, &bytes, &all, true, false)
		&& Bytes(narrow)[7] == 5 && Bytes(narrow)[8] == 0x77 && Bytes(narrow)[9] == 7 && Bytes(narrow)[6] == 0x77);
	Check("part: bytes, plain", narrow.CopyFromPart(&row, &bytes, &all, false, false) && Bytes(narrow)[8] == 0);
}

void TestCopyFrom()
{
	BSurface dest(8, 4, 2, nullptr);
	BSurface source(4, 3, 2, nullptr);
	FillSource(source);

	// Kept within a dest clip of columns 0 to 3: the block at (2, 1) loses
	// its third column; the source clip of the whole source.
	Clear(dest, 0xEEEE);
	RectangleStruct const toClip{0, 0, 4, 4};
	RectangleStruct const to{2, 1, 3, 2};
	RectangleStruct const fromClip{0, 0, 4, 3};
	RectangleStruct const from{0, 1, 3, 2};
	Check("clip: true", dest.CopyFrom(&toClip, &to, &source, &fromClip, &from, false, false));
	Check("clip: two columns", At(dest, 2, 1) == 0x201 && At(dest, 3, 1) == 0x202 && At(dest, 4, 1) == 0xEEEE
		&& At(dest, 2, 2) == 0x301 && At(dest, 3, 2) == 0x302);

	// A source clip of the first row only: one row is copied.
	Clear(dest, 0xEEEE);
	RectangleStruct const firstRow{0, 0, 4, 1};
	RectangleStruct const wide{0, 0, 8, 4};
	RectangleStruct const block{0, 0, 2, 2};
	Check("clip: the source clip", dest.CopyFrom(&wide, &block, &source, &firstRow, &block, true, false)
		&& At(dest, 0, 0) == 0x101 && At(dest, 1, 0) == 0xEEEE && At(dest, 0, 1) == 0xEEEE);

	// Nothing left: false.
	RectangleStruct const none{0, 0, 0, 0};
	Check("clip: an empty dest clip, false", !dest.CopyFrom(&none, &block, &source, &firstRow, &block, false, false));
}

// --- XSurface::PlotLine ---

std::vector<Point2D> & Plotted()
{
	static std::vector<Point2D> points;
	return points;
}

bool Plot(Point2D * point)
{
	Plotted().push_back(*point);
	return false; // not looked at
}

bool Points(std::vector<Point2D> const & expected)
{
	if (Plotted().size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (Plotted()[i].X != expected[i].X || Plotted()[i].Y != expected[i].Y) {
			return false;
		}
	}
	return true;
}

void TestPlotLine()
{
	BSurface surface(10, 8, 2, nullptr);
	RectangleStruct const whole{0, 0, 10, 8};

	// Level, given right to left: from the left end.
	Plotted().clear();
	Point2D a{5, 2};
	Point2D b{2, 2};
	Check("plot: level, true", surface.PlotLine(&whole, &a, &b, &Plot));
	Check("plot: level, left to right", Points({{2, 2}, {3, 2}, {4, 2}, {5, 2}}));
	Check("plot: the unpaired Unlock", surface.LockLevel == -1);

	// Upright, given bottom up: top down.
	Plotted().clear();
	a = Point2D{3, 4};
	b = Point2D{3, 1};
	surface.PlotLine(&whole, &a, &b, &Plot);
	Check("plot: upright, top down", Points({{3, 1}, {3, 2}, {3, 3}, {3, 4}}));

	// Wider than tall: one point per column.
	Plotted().clear();
	a = Point2D{0, 0};
	b = Point2D{4, 2};
	surface.PlotLine(&whole, &a, &b, &Plot);
	Check("plot: shallow", Points({{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}}));

	// Taller than wide, rising: one point per row.
	Plotted().clear();
	a = Point2D{1, 4};
	b = Point2D{3, 0};
	surface.PlotLine(&whole, &a, &b, &Plot);
	Check("plot: steep, rising", Points({{1, 4}, {1, 3}, {2, 2}, {2, 1}, {3, 0}}));

	// The clip's corner moves the line; the line is cut to the clip.
	Plotted().clear();
	RectangleStruct const clip{4, 3, 3, 4};
	a = Point2D{-2, 1};
	b = Point2D{5, 1};
	Check("plot: clipped, true", surface.PlotLine(&clip, &a, &b, &Plot));
	Check("plot: moved by the corner, cut to it", Points({{4, 4}, {5, 4}, {6, 4}}));

	// Nothing inside: false, no Unlock.
	Plotted().clear();
	int const locks = surface.LockLevel;
	a = Point2D{0, 9};
	b = Point2D{3, 9};
	Check("plot: outside, false", !surface.PlotLine(&clip, &a, &b, &Plot) && Plotted().empty()
		&& surface.LockLevel == locks);
}

// --- XSurface::DrawDashedLine ---

void TestDashedLine()
{
	BSurface surface(10, 6, 2, nullptr);
	bool pattern[16] = {};
	for (int i = 0; i < 16; ++i) {
		pattern[i] = i % 3 != 2; // on, on, off, ...
	}

	// Level, from offset 1: on, off, on, on, off.
	Clear(surface, 0);
	Point2D a{2, 1};
	Point2D b{6, 1};
	Check("dash: level, the index reached", surface.DrawDashedLine(&a, &b, 0x55, pattern, 1) == 6);
	Check("dash: level, the pattern from 1", At(surface, 2, 1) == 0x55 && At(surface, 3, 1) == 0
		&& At(surface, 4, 1) == 0x55 && At(surface, 5, 1) == 0x55 && At(surface, 6, 1) == 0 && At(surface, 7, 1) == 0
		&& At(surface, 1, 1) == 0);
	Check("dash: locked and unlocked", surface.LockLevel == 0);

	// The same line given right to left: drawn from the left end with the
	// index from (|dx| 4 + 1) % 16 = 5 stepping back: 5 off, 4 on, 3 on,
	// 2 off, 1 on; so the given start (6, 1) has index 1 and the dashes
	// fall as if drawn from it.
	Clear(surface, 0);
	Check("dash: reversed, the index reached", surface.DrawDashedLine(&b, &a, 0x66, pattern, 1) == 0);
	Check("dash: reversed, the dashes fall as given", At(surface, 2, 1) == 0 && At(surface, 3, 1) == 0x66
		&& At(surface, 4, 1) == 0x66 && At(surface, 5, 1) == 0 && At(surface, 6, 1) == 0x66);

	// Upright bottom up: from the bottom, each row up.
	Clear(surface, 0);
	a = Point2D{4, 4};
	b = Point2D{4, 1};
	Check("dash: upright, the index", surface.DrawDashedLine(&a, &b, 0x77, pattern, 0) == 4);
	Check("dash: upright, upwards", At(surface, 4, 4) == 0x77 && At(surface, 4, 3) == 0x77 && At(surface, 4, 2) == 0
		&& At(surface, 4, 1) == 0x77 && At(surface, 4, 5) == 0 && At(surface, 4, 0) == 0);

	// Sloped and wide: |dx| points, the far end left out.
	Clear(surface, 0);
	bool solid[16];
	for (bool & entry : solid) {
		entry = true;
	}
	a = Point2D{0, 0};
	b = Point2D{4, 2};
	Check("dash: shallow, four points", surface.DrawDashedLine(&a, &b, 0x11, solid, 3) == 7);
	Check("dash: shallow, Bresenham", At(surface, 0, 0) == 0x11 && At(surface, 1, 0) == 0x11 && At(surface, 2, 1) == 0x11
		&& At(surface, 3, 1) == 0x11 && At(surface, 4, 2) == 0);

	// Sloped and tall, rising: |dy| points.
	Clear(surface, 0);
	a = Point2D{1, 4};
	b = Point2D{3, 0};
	surface.DrawDashedLine(&a, &b, 0x22, solid, 0);
	Check("dash: steep, rising", At(surface, 1, 4) == 0x22 && At(surface, 1, 3) == 0x22 && At(surface, 2, 2) == 0x22
		&& At(surface, 2, 1) == 0x22 && At(surface, 3, 0) == 0);

	// The index wraps both ways.
	Clear(surface, 0);
	bool one[16] = {};
	one[0] = true;
	a = Point2D{0, 3};
	b = Point2D{1, 3};
	Check("dash: 15 wraps to 0", surface.DrawDashedLine(&a, &b, 0x33, one, 15) == 1 && At(surface, 0, 3) == 0
		&& At(surface, 1, 3) == 0x33);
	// Reversed with offset -18: (1 - 18) % 16 = -1 (toward zero), read as
	// 15, then 14; 13 is answered.
	Clear(surface, 0);
	one[15] = true;
	Check("dash: a negative index wraps to 15", surface.DrawDashedLine(&b, &a, 0x44, one, -18) == 13
		&& At(surface, 0, 3) == 0x44 && At(surface, 1, 3) == 0);

	// A one-byte surface: an upright line writes bytes.
	BSurface narrow(4, 3, 1, nullptr);
	for (int i = 0; i < 12; ++i) {
		Bytes(narrow)[i] = 0;
	}
	a = Point2D{1, 0};
	b = Point2D{1, 2};
	narrow.DrawDashedLine(&a, &b, 0x1234, solid, 0);
	Check("dash: one-byte pixels", Bytes(narrow)[1] == 0x34 && Bytes(narrow)[5] == 0x34 && Bytes(narrow)[9] == 0x34
		&& Bytes(narrow)[2] == 0 && Bytes(narrow)[6] == 0);
	// Quirk: a level line on it writes words, two bytes a point.
	a = Point2D{0, 1};
	b = Point2D{1, 1};
	narrow.DrawDashedLine(&a, &b, 0x1234, solid, 0);
	Check("dash: a level line writes words anyway", Bytes(narrow)[4] == 0x34 && Bytes(narrow)[5] == 0x12
		&& Bytes(narrow)[6] == 0x34 && Bytes(narrow)[7] == 0x12);
}

} // namespace

int main()
{
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	ZBuffer::Instance = nullptr;
	ABuffer::Instance = nullptr;
	TestCopyFromPart();
	TestCopyFrom();
	TestPlotLine();
	TestDashedLine();
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
