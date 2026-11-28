// DSurface's slot 15 (wave 14a, dialog pass): the soft two-pixel depth line,
// on a fake DirectDraw surface of 16 x 16 words (rows of 40 bytes) with
// 16 x 16 word depth and alpha rings, 5:6:5 shifts.
// VERIFIES 0x4BC750
//
// Expected pixels and depth words from a small Python model of the four
// loops as the disassembly runs them (each point's two pixels, the falloff
// table, the swap of loops A and C, loop A's double column step); the
// failure answers by hand.
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "runtime/fixes.h"
#include "w13s_ddraw.h"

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

struct Word
{
	int X;
	int Y;
	unsigned short Value;
};

// Fresh buffers: depth 0xFFFF, alpha 128, the screen `background`.
void Reset(unsigned short background)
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

// Every screen word is `background` but the listed ones, and every depth
// word 0xFFFF but the listed ones.
bool Matches(char const * name, unsigned short background, std::vector<Word> const & pixels,
	std::vector<Word> const & depths)
{
	bool ok = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			unsigned short expected = background;
			for (auto const & word : pixels) {
				if (word.X == x && word.Y == y) {
					expected = word.Value;
				}
			}
			if (fake->Word(x, y) != expected) {
				std::printf("  %s pixel (%d, %d) = 0x%04X, not 0x%04X\n", name, x, y, fake->Word(x, y), expected);
				ok = false;
			}
			unsigned short expectedDepth = 0xFFFF;
			for (auto const & word : depths) {
				if (word.X == x && word.Y == y) {
					expectedDepth = word.Value;
				}
			}
			if (depthWords.At(x, y) != expectedDepth) {
				std::printf("  %s depth (%d, %d) = 0x%04X, not 0x%04X\n", name, x, y, depthWords.At(x, y), expectedDepth);
				ok = false;
			}
		}
	}
	return ok;
}

RectangleStruct const whole{0, 0, 16, 16};
ColorStruct const tint{200, 100, 50};

bool Draw(int x1, int y1, int x2, int y2, int startZ, int endZ, bool writeDepth, bool red, bool green, bool blue,
	float intensity)
{
	Point2D const a{x1, y1};
	Point2D const b{x2, y2};
	return screen->DrawSubtractiveLine_AZ(&whole, &a, &b, &tint, static_cast<unsigned>(startZ),
		static_cast<unsigned>(endZ), writeDepth, red, green, blue, intensity);
}

void Loops()
{
	// The ends move by the corner of the surface less a pixel all round:
	// (1, 2) to (9, 5) is drawn from (2, 3) to (10, 6). Loop C (x the
	// longest): each point's first pixel takes the colour blended into the
	// old value of the pixel a row on, and that one the other way round. The
	// alpha word 0 at (3, 3) and the near depth at (7, 4) skip their points.
	Reset(0x7BEF);
	alphaWords.At(3, 3) = 0;
	depthWords.At(7, 4) = 0x7000;
	Check("x major", Draw(1, 2, 9, 5, 0, 0, true, true, true, true, 1.0f) && screen->LockLevel == 0);
	std::vector<Word> xMajorDepths = {{2, 3, 0x7FFC}, {4, 3, 0x7FFC}, {5, 4, 0x7FFB}, {6, 4, 0x7FFB}, {8, 5, 0x7FFA},
		{9, 5, 0x7FFA}, {7, 4, 0x7000}};
	Check("x major pixels", Matches("x major", 0x7BEF,
		{{2, 3, 0xCB26}, {4, 3, 0x9B8B}, {4, 4, 0xA36A}, {5, 4, 0xB348}, {6, 4, 0xA38A}, {5, 5, 0x8BAC},
			{6, 5, 0xA38A}, {8, 5, 0xA36A}, {9, 5, 0x9B8A}, {8, 6, 0x9B8B}, {9, 6, 0xA36A}},
		xMajorDepths));

	// Loop D (y the longest), red only at half intensity; the depth steps
	// by its own error (0 to 4 over 9 rows) and one nearer a row.
	Reset(0x7BEF);
	Check("y major", Draw(3, 1, 6, 10, 0, 4, true, true, false, false, 0.5f) && screen->LockLevel == 0);
	Check("y major pixels", Matches("y major", 0x7BEF,
		{{4, 2, 0xA3EF}, {4, 3, 0x9BEF}, {5, 3, 0x93EF}, {4, 4, 0x93EF}, {5, 4, 0x9BEF}, {5, 5, 0x9BEF},
			{5, 6, 0x9BEF}, {6, 6, 0x93EF}, {5, 7, 0x93EF}, {6, 7, 0x9BEF}, {6, 8, 0x9BEF}, {6, 9, 0x9BEF},
			{7, 9, 0x93EF}, {6, 10, 0x93EF}, {7, 10, 0x9BEF}},
		{{4, 2, 0x7FFD}, {4, 3, 0x7FFC}, {4, 4, 0x7FFC}, {4, 5, 0x7FFB}, {5, 6, 0x7FFB}, {5, 7, 0x7FFA},
			{5, 8, 0x7FFA}, {6, 9, 0x7FF9}, {6, 10, 0x7FF9}}));

	// Loop A (the depth the longest, x longer than y). Quirk: the column
	// moves two a point, the depth word one; the rise (2 rows over 10) is
	// never reached.
	Reset(0x7BEF);
	Check("z major x", Draw(1, 2, 11, 4, 0, 50, true, true, true, true, 1.0f));
	Check("z major x pixels", Matches("z major x", 0x7BEF,
		{{2, 3, 0xCB26}, {4, 3, 0xA369}, {6, 3, 0x9B6A}, {8, 3, 0x9B6A}, {10, 3, 0x938B}, {4, 4, 0x938B},
			{6, 4, 0x9B6A}, {8, 4, 0x9B6A}, {10, 4, 0xA369}},
		{{2, 3, 0x7FFC}, {3, 3, 0x7FFD}, {4, 3, 0x7FFE}, {5, 3, 0x7FFF}, {6, 3, 0x8000}}));

	// Loop B (the depth the longest, y longer than x), green and blue; the
	// depth falls from 40 one a row and one nearer a row.
	Reset(0x7BEF);
	Check("z major y", Draw(5, 1, 7, 11, 40, 0, true, false, true, true, 1.0f));
	Check("z major y pixels", Matches("z major y", 0x7BEF,
		{{6, 2, 0x7B26}, {6, 3, 0x7B69}, {7, 3, 0x7B8B}, {6, 4, 0x7B6A}, {7, 4, 0x7B6A}, {6, 5, 0x7B6A},
			{7, 5, 0x7B6A}, {6, 6, 0x7B8B}, {7, 6, 0x7B69}, {6, 7, 0x7BCE}, {7, 7, 0x7B06}, {7, 8, 0x7B69},
			{8, 8, 0x7B8B}, {7, 9, 0x7B6A}, {8, 9, 0x7B6A}, {7, 10, 0x7B6A}, {8, 10, 0x7B6A}, {7, 11, 0x7B8B},
			{8, 11, 0x7B69}},
		{{6, 2, 0x8025}, {6, 3, 0x8023}, {6, 4, 0x8021}, {6, 5, 0x801F}, {6, 6, 0x801D}, {6, 7, 0x801B},
			{7, 8, 0x8019}, {7, 9, 0x8017}, {7, 10, 0x8015}, {7, 11, 0x8013}}));

	// Given right to left and rising: swapped to run from (3, 11); the
	// second pixel is the row above; no depth written.
	Reset(0x7BEF);
	Check("upward", Draw(12, 6, 2, 10, 0, 0, false, true, true, true, 1.0f));
	Check("upward pixels", Matches("upward", 0x7BEF,
		{{11, 7, 0x938B}, {12, 7, 0x9B6A}, {9, 8, 0x9B6A}, {10, 8, 0xA369}, {11, 8, 0xAB69}, {12, 8, 0x9B6A},
			{6, 9, 0x938B}, {7, 9, 0x9B6A}, {8, 9, 0xC326}, {9, 9, 0x9B6A}, {10, 9, 0x938B}, {4, 10, 0x9B6A},
			{5, 10, 0xA369}, {6, 10, 0xAB69}, {7, 10, 0x9B6A}, {8, 10, 0x7BCE}, {3, 11, 0xCB26}, {4, 11, 0x9B6A},
			{5, 11, 0x938B}},
		{}));

	if constexpr (Fixes::Enabled) {
		// FIX SubtractiveFalloffBound: intensity 2 indexes the falloff
		// table past its end in the executable; clamped to 256 here.
		Reset(0);
		Check("bright", Draw(2, 12, 9, 13, 0, 0, false, true, true, true, 2.0f));
		Check("bright pixels", Matches("bright", 0,
			{{3, 13, 0xCB26}, {4, 13, 0xCB26}, {5, 13, 0xCB26}, {6, 13, 0xCB26}, {7, 13, 0x8A24}, {8, 13, 0x6183},
				{9, 13, 0x5962}, {4, 14, 0x5962}, {5, 14, 0x6183}, {6, 14, 0x8204}, {7, 14, 0xCB26}, {8, 14, 0xCB26},
				{9, 14, 0xCB26}},
			{}));
	}
}

void Failures()
{
	// A clip that misses the surface, and a line on the last row (off the
	// surface less a pixel all round): false before the lock.
	Reset(0x7BEF);
	int const locks = fake->Locks;
	RectangleStruct const away{40, 40, 4, 4};
	Point2D const a{1, 2};
	Point2D const b{9, 5};
	Check("away", !screen->DrawSubtractiveLine_AZ(&away, &a, &b, &tint, 0, 0, true, true, true, true, 1.0f));
	Check("last row", !Draw(0, 15, 8, 15, 0, 0, true, true, true, true, 1.0f) && fake->Locks == locks);
	// No ZBuffer, no ABuffer (FIX SubtractiveLineNoABuffer), a point:
	// false, unlocked.
	ZBuffer::Instance = nullptr;
	Check("no zbuffer", !Draw(1, 2, 9, 5, 0, 0, true, true, true, true, 1.0f) && screen->LockLevel == 0);
	Reset(0x7BEF);
	if constexpr (Fixes::Enabled) {
		// FIX SubtractiveLineNoABuffer: the executable reads through the
		// null ABuffer.
		ABuffer::Instance = nullptr;
		Check("no abuffer", !Draw(1, 2, 9, 5, 0, 0, true, true, true, true, 1.0f) && screen->LockLevel == 0);
		Reset(0x7BEF);
	}
	Check("point", !Draw(4, 4, 4, 4, 0, 9, true, true, true, true, 1.0f) && screen->LockLevel == 0);
	Check("untouched", Matches("untouched", 0x7BEF, {}, {}));
	// The lock fails: false, nothing drawn.
	Reset(0x7BEF);
	fake->LockAnswer = 1;
	Check("lock fails", !Draw(1, 2, 9, 5, 0, 0, true, true, true, true, 1.0f) && screen->LockLevel == 0);
	fake->LockAnswer = Platform::DD_OK;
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
		Loops();
		Failures();
		screen = nullptr;
		fake = nullptr;
	}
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
