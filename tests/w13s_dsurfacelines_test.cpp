// The DirectDraw surface's line slots (wave 13a, surface pass): the alpha
// lines, the gradient line, the three depth lines, the colour spill and
// XSurface's ellipse, on a fake DirectDraw surface of 16 x 16 words (rows of
// 40 bytes) with 16 x 16 word depth and alpha rings.
// VERIFIES 0x4C0E30
// VERIFIES 0x4C0750
// VERIFIES 0x4BF750
// VERIFIES 0x4BFD30
// VERIFIES 0x4BBCA0
// VERIFIES 0x4BDF00
// VERIFIES 0x4BE9D0
// VERIFIES 0x7BB350
//
// Expected values by hand from the disassembly (5:6:5 shifts: red 11/3,
// green 5/2, blue 0/3); the ellipse's pixels from a small Python model of
// its two midpoint loops.
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "runtime/fixes.h"
#include "w13s_ddraw.h"

#include <algorithm>
#include <cstdio>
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

// A 16 by 16 word ring with a padding row before and after.
struct RingSurface : Surface
{
	RingSurface() : Surface(16, 16), Words(16 + 256 + 16, 0) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(16 + y * 16 + x)]; }
	bool Unlock() override { return true; }
	unsigned short & At(int x, int y) { return Words[static_cast<std::size_t>(16 + y * 16 + x)]; }
	void Fill(unsigned short value)
	{
		for (auto & word : Words) {
			word = value;
		}
	}
	std::vector<unsigned short> Words;
};

RingSurface depthWords;
RingSurface alphaWords;
ZBuffer depth;
ABuffer alpha;
FakeDDSurface * fake = nullptr;
DSurface * screen = nullptr;

unsigned short & Pixel(int x, int y)
{
	return fake->Word(x, y);
}

// Fresh buffers: depth 0xFFFF, alpha 128, the screen `background`.
void Reset(unsigned short background = 0)
{
	depthWords.Fill(0xFFFF);
	alphaWords.Fill(128);
	fake->FillWords(background);
	fake->LockAnswer = Platform::DD_OK;
	screen->LockLevel = 0;
	depth.Surface = &depthWords;
	depth.Bounds = RectangleStruct{0, 0, 16, 16};
	depth.BufferOffset = 0;
	depth.BufferHead = &depthWords.Words[16];
	depth.BufferTail = &depthWords.Words[16 + 256];
	depth.BufferSize = 512;
	depth.Unknown24 = 0x8000;
	depth.Width = 16;
	depth.Height = 16;
	alpha.Surface = &alphaWords;
	alpha.Bounds = RectangleStruct{0, 0, 16, 16};
	alpha.BufferPosition = 0;
	alpha.BufferHead = &alphaWords.Words[16];
	alpha.BufferTail = &alphaWords.Words[16 + 256];
	alpha.BufferSize = 512;
	alpha.Width = 16;
	alpha.Height = 16;
	ZBuffer::Instance = &depth;
	ABuffer::Instance = &alpha;
}

// The screen's pixels of value `value` are exactly `points`.
bool Exactly(std::vector<Point2D> const & points, unsigned short value)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			bool const listed = std::any_of(points.begin(), points.end(),
				[&](Point2D const & point) { return point.X == x && point.Y == y; });
			if (listed != (Pixel(x, y) == value)) {
				std::printf("  pixel (%d, %d) = 0x%04X\n", x, y, Pixel(x, y));
				return false;
			}
		}
	}
	return true;
}

void AlphaLines()
{
	// 0x4C0E30: drawn where the alpha word is set (or, with `unknown`, 0).
	Reset();
	alphaWords.At(4, 3) = 0;
	Point2D a{2, 3};
	Point2D b{6, 3};
	Check("line horizontal", screen->DrawLine_(&a, &b, 0x1111, false) && screen->LockLevel == 0);
	Check("line horizontal pixels", Exactly({{2, 3}, {3, 3}, {5, 3}, {6, 3}}, 0x1111));
	Check("line unknown", screen->DrawLine_(&b, &a, 0x2222, true) && Exactly({{4, 3}}, 0x2222));

	Reset();
	Point2D c{8, 1};
	Point2D d{8, 4};
	Point2D e{9, 4};
	Point2D f{9, 1};
	screen->DrawLine_(&c, &d, 0x3333, false);
	screen->DrawLine_(&e, &f, 0x3333, false);
	Check("line vertical", Exactly({{8, 1}, {8, 2}, {8, 3}, {8, 4}, {9, 1}, {9, 2}, {9, 3}, {9, 4}}, 0x3333));

	// x the longer: the far end not drawn; the alpha word follows the
	// points (the zero at (2, 9) is skipped).
	Reset();
	alphaWords.At(2, 9) = 0;
	Point2D g{0, 8};
	Point2D h{4, 10};
	screen->DrawLine_(&g, &h, 0x4444, false);
	Check("line x major", Exactly({{0, 8}, {1, 8}, {3, 9}}, 0x4444));
	// y the longer.
	Reset();
	Point2D i{10, 5};
	Point2D j{11, 9};
	screen->DrawLine_(&i, &j, 0x5555, false);
	Check("line y major", Exactly({{10, 5}, {10, 6}, {10, 7}, {11, 8}}, 0x5555));

	// Clipped to the surface; off it nothing.
	Reset();
	Point2D k{-5, 12};
	Point2D l{3, 12};
	Check("line clipped", screen->DrawLine_(&k, &l, 0x6666, false) && Exactly({{0, 12}, {1, 12}, {2, 12}, {3, 12}}, 0x6666));
	Point2D m{20, 0};
	Point2D n{30, 0};
	Check("line off", !screen->DrawLine_(&m, &n, 0x6666, false) && screen->LockLevel == 0);
	fake->LockAnswer = Platform::DDERR_SURFACELOST;
	Check("line lock fails", !screen->DrawLine_(&a, &b, 0x6666, false) && screen->LockLevel == 0);
	fake->LockAnswer = Platform::DD_OK;

	// 0x4C0750: the pattern's index from `offset`.
	bool const pattern[16] = {true, false, true, true, false, true, false, false, true, true, true, true, false, false,
		false, true};
	Reset();
	Point2D p{0, 14};
	Point2D q{5, 14};
	Check("dashed index", screen->DrawDashedLine_(&p, &q, 0x7777, pattern, 0, false) == 6);
	Check("dashed pixels", Exactly({{0, 14}, {2, 14}, {3, 14}, {5, 14}}, 0x7777));
	Reset();
	Check("dashed wrap", screen->DrawDashedLine_(&p, &q, 0x7777, pattern, 14, false) == 4);
	Check("dashed wrap pixels", Exactly({{1, 14}, {2, 14}, {4, 14}, {5, 14}}, 0x7777));
	// Right to left: drawn left to right with the index running down from
	// (5 + 0) % 16.
	Reset();
	Point2D r{5, 15};
	Point2D s{0, 15};
	Check("dashed reversed", screen->DrawDashedLine_(&r, &s, 0x7777, pattern, 0, false) == -1);
	Check("dashed reversed pixels", Exactly({{0, 15}, {2, 15}, {3, 15}, {5, 15}}, 0x7777));
	// `unknown`: only where the alpha word is 0.
	Reset();
	alphaWords.At(3, 14) = 0;
	alphaWords.At(4, 14) = 0;
	Check("dashed unknown", screen->DrawDashedLine_(&p, &q, 0x7777, pattern, 0, true) == 6
		&& Exactly({{3, 14}}, 0x7777));
	// A failed lock answers the offset as computed.
	fake->LockAnswer = Platform::DDERR_SURFACELOST;
	Check("dashed lock fails", screen->DrawDashedLine_(&r, &s, 0x7777, pattern, 3, false) == 8);
	fake->LockAnswer = Platform::DD_OK;
}

void Gradient()
{
	Reset(0x1111);
	RectangleStruct const whole{0, 0, 16, 16};
	ColorStruct const black{0, 0, 0};
	ColorStruct const white{255, 255, 255};
	float step = 0.5f;
	float amount = 0.0f;
	Point2D a{0, 0};
	Point2D b{3, 0};
	// 0, 0.5 (127.5 truncated: 0x7BEF), 1, then 1.5 bounces back to 1.
	Check("gradient", screen->DrawGradientLine(&whole, &a, &b, &black, &white, &step, &amount) && screen->LockLevel == 0);
	Check("gradient pixels", Pixel(0, 0) == 0 && Pixel(1, 0) == 0x7BEF && Pixel(2, 0) == 0xFFFF && Pixel(3, 0) == 0xFFFF
		&& Pixel(4, 0) == 0x1111);
	Check("gradient bounce", amount == 0.5f && step == -0.5f);
	// Upward and bouncing at 0.
	Point2D c{10, 3};
	Point2D d{10, 1};
	screen->DrawGradientLine(&whole, &c, &d, &black, &white, &step, &amount);
	Check("gradient vertical", Pixel(10, 3) == 0x7BEF && Pixel(10, 2) == 0 && Pixel(10, 1) == 0 && Pixel(10, 0) == 0x1111
		&& Pixel(10, 4) == 0x1111);
	// The bounce at 0 turns the step; the last point moves the amount on.
	Check("gradient bounce low", amount == 0.5f && step == 0.5f);
	// The clip's corner moves the line; x the longer visits both ends.
	Reset(0x1111);
	RectangleStruct const inner{4, 4, 8, 8};
	step = 0.0f;
	amount = 1.0f;
	Point2D e{0, 0};
	Point2D f{4, 2};
	screen->DrawGradientLine(&inner, &e, &f, &black, &white, &step, &amount);
	Check("gradient x major", Exactly({{4, 4}, {5, 4}, {6, 5}, {7, 5}, {8, 6}}, 0xFFFF));
	Point2D g{20, 20};
	Point2D h{30, 20};
	Check("gradient off", !screen->DrawGradientLine(&inner, &g, &h, &black, &white, &step, &amount));
}

void DepthLines()
{
	// 0x4BFD30: alpha 0x7F the colour as it is, 64 half of each component,
	// 0 nothing; the depth written where drawn.
	Reset();
	alphaWords.At(1, 2) = 0x7F;
	alphaWords.At(3, 2) = 64;
	alphaWords.At(4, 2) = 0;
	RectangleStruct const whole{0, 0, 16, 16};
	Point2D a{1, 2};
	Point2D b{5, 2};
	Check("color line", screen->DrawLineColor_AZ(&whole, &a, &b, 0xFFFF, 0, 0, true) && screen->LockLevel == 0);
	Check("color line pixels", Pixel(1, 2) == 0xFFFF && Pixel(2, 2) == 0xFFFF && Pixel(3, 2) == 0x7BEF && Pixel(4, 2) == 0
		&& Pixel(5, 2) == 0);
	Check("color line depth", depthWords.At(1, 2) == 0x7FFE && depthWords.At(3, 2) == 0x7FFE
		&& depthWords.At(4, 2) == 0xFFFF && depthWords.At(5, 2) == 0xFFFF);
	// The depth test: drawn only below the depth word (0x8000 - 6 here).
	Reset();
	depthWords.At(2, 6) = 0x7FFA;
	depthWords.At(3, 6) = 0x7FFB;
	Point2D c{1, 6};
	Point2D d{4, 6};
	screen->DrawLineColor_AZ(&whole, &c, &d, 0x1234, 0, 0, false);
	Check("color line depth test", Exactly({{1, 6}, {3, 6}}, 0x1234) && depthWords.At(1, 6) == 0xFFFF);
	// Downward: the depth one nearer a row.
	Reset();
	Point2D e{2, 9};
	Point2D f{2, 12};
	screen->DrawLineColor_AZ(&whole, &e, &f, 0x0F0F, 0, 0, true);
	Check("color line vertical", Exactly({{2, 9}, {2, 10}, {2, 11}}, 0x0F0F) && depthWords.At(2, 9) == 0x7FF7
		&& depthWords.At(2, 10) == 0x7FF6 && depthWords.At(2, 11) == 0x7FF5 && depthWords.At(2, 12) == 0xFFFF);
	// A clipped end gets its share of the depth: (-4, 14) at 0 to (4, 14) at
	// 8 starts at (0, 14) at 4.
	Reset();
	Point2D g{-4, 14};
	Point2D h{4, 14};
	screen->DrawLineColor_AZ(&whole, &g, &h, 0xFFFF, 0, 8, true);
	Check("color line clipped", Exactly({{0, 14}, {1, 14}, {2, 14}, {3, 14}}, 0xFFFF) && depthWords.At(0, 14) == 0x7FF6
		&& depthWords.At(1, 14) == 0x7FF7 && depthWords.At(2, 14) == 0x7FF8 && depthWords.At(3, 14) == 0x7FF9);
	// A clip that misses the surface; no depth buffer (the lock is kept, a
	// quirk); no alpha buffer (FIX DepthLineNoABuffer).
	RectangleStruct const away{40, 40, 4, 4};
	Check("color line away", !screen->DrawLineColor_AZ(&away, &a, &b, 0xFFFF, 0, 0, true));
	Reset();
	ZBuffer::Instance = nullptr;
	Check("color line no zbuffer", !screen->DrawLineColor_AZ(&whole, &a, &b, 0xFFFF, 0, 0, true)
		&& screen->LockLevel == 1);
	screen->Unlock();
	if constexpr (Fixes::Enabled) {
		// FIX DepthLineNoABuffer: the executable reads through the null
		// ABuffer.
		Reset();
		ABuffer::Instance = nullptr;
		Check("color line no abuffer", !screen->DrawLineColor_AZ(&whole, &a, &b, 0xFFFF, 0, 0, true) && Exactly({}, 0xFFFF));
		screen->Unlock();
	}

	// 0x4BBCA0: each component c becomes c + c * multiplier / 256, at most
	// 255; no alpha buffer read.
	Reset(0x7BEF);
	ABuffer::Instance = nullptr;
	Point2D i{0, 1};
	Point2D j{3, 1};
	Check("multiply", screen->DrawMultiplyingLine_AZ(&whole, &i, &j, 128, 0, 0, false) && screen->LockLevel == 0);
	Check("multiply pixels", Exactly({{0, 1}, {1, 1}, {2, 1}}, 0xB5D6) && depthWords.At(0, 1) == 0xFFFF);
	Reset(0x7BEF);
	screen->DrawMultiplyingLine_AZ(&whole, &i, &j, 512, 0, 0, true);
	Check("multiply clamp", Exactly({{0, 1}, {1, 1}, {2, 1}}, 0xFFFF) && depthWords.At(0, 1) == 0x7FFF);
	Reset(0x7BEF);
	screen->DrawMultiplyingLine_AZ(&whole, &i, &j, static_cast<unsigned>(-128), 0, 0, false);
	Check("multiply darker", Exactly({{0, 1}, {1, 1}, {2, 1}}, 0x39E7));

	// 0x4BDF00: (100, 50, 8) at 0.5 is (50, 25, 4), times the alpha word /
	// 128, added through the spill. Quirk: the alpha word of the left end
	// is used all along the row.
	Reset(0x7BEF);
	alphaWords.At(2, 3) = 0;
	ColorStruct const tint{100, 50, 8};
	Point2D k{1, 3};
	Point2D l{5, 3};
	Check("rgb multiply", screen->DrawRGBMultiplyingLine_AZ(&whole, &k, &l, &tint, 0.5f, 0, 0) && screen->LockLevel == 0);
	Check("rgb multiply pixels", Exactly({{1, 3}, {2, 3}, {3, 3}, {4, 3}}, 0xACAF) && depthWords.At(1, 3) == 0xFFFF);
	Reset(0x7BEF);
	alphaWords.At(1, 4) = 0;
	Point2D m{1, 4};
	Point2D n{5, 4};
	screen->DrawRGBMultiplyingLine_AZ(&whole, &m, &n, &tint, 0.5f, 0, 0);
	Check("rgb multiply alpha 0", Exactly({}, 0xACAF) && Pixel(1, 4) == 0x7BEF);
	int const locks = fake->Locks;
	Check("rgb multiply too faint", !screen->DrawRGBMultiplyingLine_AZ(&whole, &k, &l, &tint, 0.05f, 0, 0)
		&& fake->Locks == locks);
	ZBuffer::Instance = nullptr;
	ABuffer::Instance = nullptr;
}

void Spill()
{
	ColorStruct const a{200, 100, 50};
	Check("spill one", Drawing::AddColorSpill(&a, 100, 0, 0) == 0xFBC9);
	ColorStruct const b{255, 255, 255};
	Check("spill three", Drawing::AddColorSpill(&b, 10, 10, 10) == 0xFFFF);
	ColorStruct const c{250, 250, 10};
	Check("spill two", Drawing::AddColorSpill(&c, 10, 10, 0) == 0xFFE2);
	ColorStruct const d{10, 10, 10};
	Check("spill no floor", Drawing::AddColorSpill(&d, -20, 0, 0) == 0xFFFFF041u);
	ColorStruct const e{255, 0, 0};
	Check("spill at 255", Drawing::AddColorSpill(&e, 0, 0, 0) == 0xF800);
}

void Ellipse()
{
	BSurface surface(20, 20);
	auto * const words = static_cast<unsigned short *>(surface.Buffer.Block);
	std::fill(words, words + 400, static_cast<unsigned short>(0));
	RectangleStruct const clip{0, 0, 20, 20};
	Check("ellipse", surface.DrawEllipse(8, 8, 5, 3, clip, 0xABCD) && surface.LockLevel == 0);
	std::vector<std::pair<int, int>> const expected = {{3, 7}, {3, 8}, {3, 9}, {4, 6}, {4, 10}, {5, 6}, {5, 10}, {6, 5},
		{6, 11}, {7, 5}, {7, 11}, {8, 5}, {8, 11}, {9, 5}, {9, 11}, {10, 5}, {10, 11}, {11, 6}, {11, 10}, {12, 6},
		{12, 10}, {13, 7}, {13, 8}, {13, 9}};
	int drawn = 0;
	bool match = true;
	for (int y = 0; y < 20; ++y) {
		for (int x = 0; x < 20; ++x) {
			bool const listed = std::find(expected.begin(), expected.end(), std::make_pair(x, y)) != expected.end();
			bool const set = words[y * 20 + x] == 0xABCD;
			drawn += set ? 1 : 0;
			match = match && listed == set;
		}
	}
	Check("ellipse pixels", match && drawn == 24);
	// Cut by the clip at the left edge.
	std::fill(words, words + 400, static_cast<unsigned short>(0));
	surface.DrawEllipse(2, 8, 5, 3, clip, 0xABCD);
	std::vector<std::pair<int, int>> const cut = {{0, 5}, {0, 11}, {1, 5}, {1, 11}, {2, 5}, {2, 11}, {3, 5}, {3, 11},
		{4, 5}, {4, 11}, {5, 6}, {5, 10}, {6, 6}, {6, 10}, {7, 7}, {7, 8}, {7, 9}};
	drawn = 0;
	match = true;
	for (int y = 0; y < 20; ++y) {
		for (int x = 0; x < 20; ++x) {
			bool const listed = std::find(cut.begin(), cut.end(), std::make_pair(x, y)) != cut.end();
			bool const set = words[y * 20 + x] == 0xABCD;
			drawn += set ? 1 : 0;
			match = match && listed == set;
		}
	}
	Check("ellipse clipped", match && drawn == 17);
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
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	DSurface::IsFocused = true;
	{
		FakeDDSurface surface(16, 16);
		fake = &surface;
		DSurface dsurface(&surface);
		screen = &dsurface;
		AlphaLines();
		Gradient();
		DepthLines();
		// A surface of four bytes a pixel draws none of the alpha lines.
		FakeDDSurface wide(16, 16, 0, 32);
		DSurface other(&wide);
		Point2D a{0, 0};
		Point2D b{3, 0};
		bool const pattern[16] = {true};
		Check("not 16 bits", !other.DrawLine_(&a, &b, 1, false) && other.DrawDashedLine_(&a, &b, 1, pattern, 5, false) == 0
			&& wide.Locks == 0);
		screen = nullptr;
		fake = nullptr;
	}
	Spill();
	Ellipse();
	DSurface::IsFocused = false;
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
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
	std::printf("ok\n");
	return 0;
}
