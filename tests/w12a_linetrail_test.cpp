// The line trails' drawing and the fading line drawer (wave 12a).
// VERIFIES 0x4BEAC0 (DSurface::DrawBlendedLine_AZ)
// VERIFIES 0x556C00 (LineTrail::Draw)
//
// Expected values by hand from the disassembly, except the depths along the
// line whose end the clipping moved (Clip, the second line), which come
// from a Python model of the x-major walk with the chopped interpolation.
// The lines are drawn on a 16 by 16 BSurface in 5:6:5 pixels, through
// depth and alpha buffers on 16 by 16 word surfaces with a padding row
// before the ring's head and after its tail (0xFFFF in the depth buffer,
// 128 in the alpha one), so a ring step that does not wrap reads the
// padding and draws. The trail walk is seen through the Lock of a
// recording surface with no ZBuffer: the drawer stops right after it, once
// per line, at the line's left end.
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "linetrail/linetrail.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int actual, int expected)
{
	if (actual != expected) {
		std::printf("FAIL: %s (%d, expected %d)\n", what, actual, expected);
		++failures;
	}
}

// A 16 by 16 word surface with a padding row before and after.
struct RingSurface : Surface
{
	RingSurface() : Surface(16, 16), Words(16 + 256 + 16, 0) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(16 + y * 16 + x)]; }
	bool Unlock() override { return true; }
	unsigned short & At(int x, int y) { return Words[static_cast<std::size_t>(16 + y * 16 + x)]; }
	void Fill(unsigned short ring, unsigned short padding)
	{
		for (std::size_t i = 0; i < Words.size(); ++i) {
			Words[i] = (i >= 16 && i < 16 + 256) ? ring : padding;
		}
	}
	std::vector<unsigned short> Words;
};

// Records where each line locks it.
struct LockLog : Surface
{
	LockLog() : Surface(640, 400) {}
	void * Lock(int x, int y) override
	{
		Locks.push_back(Point2D{x, y});
		return nullptr;
	}
	bool Unlock() override { return true; }
	std::vector<Point2D> Locks;
};

RingSurface depthWords;
RingSurface alphaWords;
ZBuffer depth;
ABuffer alpha;
BSurface * screen = nullptr;

// On black at intensity 128 and alpha 128: (100, 50, 20), packed
// (12 << 11) | (12 << 5) | 2.
int const OnBlack = 24962;
ColorStruct const Colour{200, 100, 40};

unsigned short & Pixel(int x, int y)
{
	return static_cast<unsigned short *>(screen->Buffer.Block)[y * 16 + x];
}

// Fresh buffers: depth 0xFFFF, alpha 128, black screen, rings at their
// heads, both views at row 0.
void Reset()
{
	depthWords.Fill(0xFFFF, 0xFFFF);
	alphaWords.Fill(128, 128);
	for (int i = 0; i < 256; ++i) {
		static_cast<unsigned short *>(screen->Buffer.Block)[i] = 0;
	}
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

bool Draw(RectangleStruct const & clip, Point2D start, Point2D end, int intensity, int startZ, int endZ,
	Surface * surface = nullptr)
{
	return DSurface::DrawBlendedLine_AZ(surface != nullptr ? surface : screen, &clip, &start, &end, &Colour, intensity,
		startZ, endZ);
}

// The pixels of the screen other than `drawn` are all `background`.
bool OnlyThese(std::vector<Point2D> const & drawn, int background = 0)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			bool listed = false;
			for (Point2D const & point : drawn) {
				listed = listed || (point.X == x && point.Y == y);
			}
			if (!listed && Pixel(x, y) != background) {
				return false;
			}
		}
	}
	return true;
}

RectangleStruct const Whole{0, 0, 16, 16};

void TestRow()
{
	// (2, 5) to (6, 5) at depth 10: x the longest, the last end not drawn.
	// The depth 0x8000 - 5 + 10 = 32773 at every point.
	Reset();
	Check("row: true", Draw(Whole, {2, 5}, {6, 5}, 128, 10, 10));
	CheckIs("row: (2, 5)", Pixel(2, 5), OnBlack);
	CheckIs("row: (5, 5)", Pixel(5, 5), OnBlack);
	Check("row: x 2 to 5 only", OnlyThese({{2, 5}, {3, 5}, {4, 5}, {5, 5}}));
	CheckIs("row: unlocked", screen->LockLevel, 0);

	// Equal depth hides, one more shows; alpha 0 hides; alpha 64 halves:
	// (50, 25, 10), packed (6 << 11) | (6 << 5) | 1.
	Reset();
	depthWords.At(4, 5) = 32773;
	depthWords.At(5, 5) = 32774;
	alphaWords.At(3, 5) = 0;
	alphaWords.At(2, 5) = 64;
	Draw(Whole, {2, 5}, {6, 5}, 128, 10, 10);
	CheckIs("row: alpha 64", Pixel(2, 5), 12481);
	CheckIs("row: alpha 0", Pixel(3, 5), 0);
	CheckIs("row: equal depth", Pixel(4, 5), 0);
	CheckIs("row: one farther", Pixel(5, 5), OnBlack);

	// Over white: (248, 252, 248) faded by 128 / 256 plus the line's
	// (100, 50, 20): (224, 176, 144), packed (28, 44, 18). At intensity
	// 64: faded by 192 / 256, (186, 189, 186), plus (50, 25, 10): (236,
	// 214, 196), packed (29, 53, 24).
	Reset();
	Pixel(3, 5) = 0xFFFF;
	Pixel(4, 5) = 0xFFFF;
	Draw(Whole, {3, 5}, {4, 5}, 128, 0, 0);
	Draw(Whole, {4, 5}, {5, 5}, 64, 0, 0);
	CheckIs("row: over white", Pixel(3, 5), (28 << 11) | (44 << 5) | 18);
	CheckIs("row: over white, intensity 64", Pixel(4, 5), (29 << 11) | (53 << 5) | 24);

	// Alpha 1024, nothing masked: red 800 >> 3 = 100 runs past the word,
	// green 400 >> 2 = 100 into red's bits: 0x32000 | 0xC80 | 0x14.
	Reset();
	alphaWords.At(2, 5) = 1024;
	Draw(Whole, {2, 5}, {3, 5}, 128, 0, 0);
	CheckIs("row: no masking", Pixel(2, 5), 0x2C94);
}

void TestGates()
{
	Reset();
	Check("gates: intensity 7", !Draw(Whole, {2, 5}, {6, 5}, 7, 0, 0) && screen->LockLevel == 0 && OnlyThese({}));
	Check("gates: intensity 8", Draw(Whole, {2, 5}, {3, 5}, 8, 0, 0) && screen->LockLevel == 0);
	Reset();
	Check("gates: a clip off the surface", !Draw(RectangleStruct{20, 20, 5, 5}, {0, 0}, {2, 0}, 128, 0, 0)
		&& screen->LockLevel == 0);
	Check("gates: a line off the clip", !Draw(Whole, {2, 20}, {6, 20}, 128, 0, 0) && screen->LockLevel == 0);
	if constexpr (Fixes::Enabled) {
		// FIX BlendedLineNoSurface: the executable calls through the null
		// surface.
		Check("gates: no surface", !DSurface::DrawBlendedLine_AZ(nullptr, &Whole, nullptr, nullptr, nullptr, 128, 0, 0));
	}
	Check("gates: below 8 with no surface", !DSurface::DrawBlendedLine_AZ(nullptr, nullptr, nullptr, nullptr, nullptr, 7, 0, 0));

	ZBuffer::Instance = nullptr;
	Check("gates: no ZBuffer: false, left locked", !Draw(Whole, {2, 5}, {6, 5}, 128, 0, 0) && screen->LockLevel == 1
		&& OnlyThese({}));
	Reset();
	if constexpr (Fixes::Enabled) {
		// FIX BlendedLineNoABuffer: the executable reads through the null
		// ABuffer.
		ABuffer::Instance = nullptr;
		Check("gates: no ABuffer: false, left locked", !Draw(Whole, {2, 5}, {6, 5}, 128, 0, 0) && screen->LockLevel == 1
			&& OnlyThese({}));
		Reset();
	}
	XSurface bare(16, 16); // Lock: null
	Check("gates: no pixels: false, left locked", !Draw(Whole, {2, 5}, {6, 5}, 128, 0, 0, &bare) && bare.LockLevel == 1);
	Check("gates: a point: true, nothing drawn", Draw(Whole, {4, 4}, {4, 4}, 128, 0, 0) && screen->LockLevel == 0
		&& OnlyThese({}));
}

void TestOrigin()
{
	// The clip {3, 2, 10, 10}: (0, 0) to (2, 0) is (3, 2) to (5, 2). The
	// depth view starts at row 1, the alpha view at row 2: depth words
	// from row 1, alpha words from row 0. The depth is 0x8000 + 1, less
	// the row 2 and the clip's Y 2 again: 32765.
	Reset();
	depth.Bounds.Y = 1;
	alpha.Bounds.Y = 2;
	depthWords.At(3, 1) = 32765;
	depthWords.At(4, 1) = 32766;
	alphaWords.At(4, 0) = 64;
	alphaWords.At(3, 2) = 0;
	alphaWords.At(4, 2) = 0;
	Draw(RectangleStruct{3, 2, 10, 10}, {0, 0}, {2, 0}, 128, 0, 0);
	CheckIs("origin: (3, 2) hidden", Pixel(3, 2), 0);
	CheckIs("origin: (4, 2) by the alpha word of row 0", Pixel(4, 2), 12481);
	Check("origin: nothing else", OnlyThese({{4, 2}}));
}

void TestColumn()
{
	// (5, 10) at depth 0 to (3, 4) at depth 3: swapped with their depths,
	// (3, 4) at 3 to (5, 10) at 0. y the longest: (3, 4) 32767, (3, 5)
	// 32766, (4, 6) 32764, (4, 7) 32763, (4, 8) 32761, (5, 9) 32760.
	Reset();
	depthWords.At(4, 7) = 32763;
	depthWords.At(4, 8) = 32762;
	depthWords.At(5, 9) = 32760;
	Check("column: true", Draw(Whole, {5, 10}, {3, 4}, 128, 0, 3));
	CheckIs("column: (3, 4)", Pixel(3, 4), OnBlack);
	CheckIs("column: (3, 5)", Pixel(3, 5), OnBlack);
	CheckIs("column: (4, 6)", Pixel(4, 6), OnBlack);
	CheckIs("column: (4, 7) hidden", Pixel(4, 7), 0);
	CheckIs("column: (4, 8)", Pixel(4, 8), OnBlack);
	CheckIs("column: (5, 9) hidden", Pixel(5, 9), 0);
	Check("column: nothing else", OnlyThese({{3, 4}, {3, 5}, {4, 6}, {4, 8}}));
}

void TestDepthMajor()
{
	// (4, 6) at 0 to (6, 5) at 5: depth the longest, upward (rows back,
	// depth up by one a row). Both views start at row 6: the words of
	// (4, 0), (4, 0), (5, 0), then a row back past the head to (5, 15),
	// then (6, 15). Depths 32768, 32769, 32770, 32772, 32773. (4, 6) is
	// drawn twice: over (96, 48, 16), faded to (48, 24, 8) plus the
	// line's: (148, 74, 28), packed (18, 18, 3).
	Reset();
	depth.Bounds.Y = 6;
	alpha.Bounds.Y = 6;
	depthWords.At(5, 15) = 32773;
	depthWords.At(6, 15) = 32773;
	alphaWords.At(5, 15) = 64;
	Check("depth: true", Draw(Whole, {4, 6}, {6, 5}, 128, 0, 5));
	CheckIs("depth: (4, 6) twice", Pixel(4, 6), (18 << 11) | (18 << 5) | 3);
	CheckIs("depth: (5, 6)", Pixel(5, 6), OnBlack);
	CheckIs("depth: (5, 5) by the wrapped alpha word", Pixel(5, 5), 12481);
	CheckIs("depth: (6, 5) hidden by the wrapped depth word", Pixel(6, 5), 0);
	Check("depth: nothing else", OnlyThese({{4, 6}, {5, 6}, {5, 5}}));
	CheckIs("depth: unlocked", screen->LockLevel, 0);
}

void TestRing()
{
	// The depth ring starts 344 bytes on: (2, 5) is ring word 254, (3, 5)
	// 255, (4, 5) wraps to word 0, (5, 5) word 1.
	Reset();
	depth.BufferOffset = 344;
	depthWords.At(0, 0) = 0;
	Draw(Whole, {2, 5}, {6, 5}, 128, 0, 0);
	Check("ring: (4, 5) by ring word 0", OnlyThese({{2, 5}, {3, 5}, {5, 5}}) && Pixel(2, 5) == OnBlack
		&& Pixel(3, 5) == OnBlack && Pixel(5, 5) == OnBlack);
}

void TestClip()
{
	// (-4, 2) at 0 to (12, 2) at 16: the left end moves to (0, 2), its
	// depth 16 less 12 / 16 of 16: 4. Depths 0x8000 - 2 + 4 = 32770 on,
	// one more a pixel.
	Reset();
	depthWords.At(0, 2) = 32770;
	depthWords.At(1, 2) = 32772;
	depthWords.At(2, 2) = 32772;
	Draw(Whole, {-4, 2}, {12, 2}, 128, 0, 16);
	CheckIs("clip: (0, 2) at 4", Pixel(0, 2), 0);
	CheckIs("clip: (1, 2)", Pixel(1, 2), OnBlack);
	CheckIs("clip: (2, 2) hidden at 32772", Pixel(2, 2), 0);
	CheckIs("clip: (11, 2)", Pixel(11, 2), OnBlack);
	CheckIs("clip: (12, 2) not drawn", Pixel(12, 2), 0);

	// (2, 7) at 0 to (20, 7) at 18: the right end moves to (15, 7), its
	// depth 13 / 18 of 18, chopped: 12.999... and truncated, 12 (13 when
	// rounded to nearest). Depths from 32761: 32767 at (9, 7), 32772 at
	// (14, 7) (32768 and 32773 with 13).
	Reset();
	depthWords.At(9, 7) = 32768;
	depthWords.At(14, 7) = 32773;
	Draw(Whole, {2, 7}, {20, 7}, 128, 0, 18);
	CheckIs("clip: (9, 7) at 32767", Pixel(9, 7), OnBlack);
	CheckIs("clip: (14, 7) at 32772", Pixel(14, 7), OnBlack);
	CheckIs("clip: (15, 7) the last end", Pixel(15, 7), 0);
}

// The trail walk: client points (x * 60 / 2 - y * 60 / 2, x * 30 / 2 + y *
// 30 / 2, each / 256), heights 0. (128n, 128n) is (0, 15n): the lines are
// upright and lock at the newer node's point.
CoordStruct Node(int n)
{
	return CoordStruct{128 * n, 128 * n, 0};
}

void TestWalk()
{
	LockLog log;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &log;
	ZBuffer::Instance = nullptr;
	int const before = LineTrail::Array.Count;
	{
		LineTrail trail;
		trail.ActiveSlot = 5;
		trail.Trails[5].Value = 100;
		trail.Trails[6].Position = Node(2);
		trail.Trails[6].Value = 100;
		trail.Draw();
		Check("walk: the newest at the zero position: nothing", log.Locks.empty());

		trail.Trails[5].Position = Node(1);
		trail.Trails[6].Position = CoordStruct{0, 0, 0};
		trail.Draw();
		Check("walk: the next at the zero position: nothing", log.Locks.empty());

		trail.Trails[6].Position = Node(2);
		trail.Trails[6].Value = 50;
		trail.Trails[7].Position = Node(3);
		trail.Trails[7].Value = 0;
		trail.Trails[8].Position = Node(4);
		trail.Trails[8].Value = 90;
		trail.Draw();
		Check("walk: 5 to 6, 6 to 7, then a node at 0", log.Locks.size() == 2 && log.Locks[0].X == 0
			&& log.Locks[0].Y == 15 && log.Locks[1].X == 0 && log.Locks[1].Y == 30);

		log.Locks.clear();
		trail.Trails[5].Value = 7;
		trail.Draw();
		Check("walk: a line below 8 is not drawn, the next one is", log.Locks.size() == 1 && log.Locks[0].Y == 30);

		// Every node placed and lit, newest 31: 31 lines, 31 to 0 first,
		// 29 to 30 last; the newest is never a line's far end. Odd nodes
		// at (0, 30), even at (0, 15).
		log.Locks.clear();
		trail.ActiveSlot = 31;
		for (int i = 0; i < 32; ++i) {
			trail.Trails[i].Position = Node(1 + i % 2);
			trail.Trails[i].Value = 100;
		}
		trail.Draw();
		Check("walk: round the ring", log.Locks.size() == 31 && log.Locks[0].Y == 30 && log.Locks[1].Y == 15
			&& log.Locks[30].Y == 30);

		// No tactical view: the executable converts through null; with the
		// fix nothing.
		if constexpr (Fixes::Enabled) {
			log.Locks.clear();
			TacticalClass * const savedTactical = TacticalClass::Instance;
			TacticalClass::Instance = nullptr;
			trail.Draw();
			TacticalClass::Instance = savedTactical;
			Check("walk: no tactical view (fix)", log.Locks.empty());
		}
	}
	LineTrail::Array.Count = before;
	DSurface::Composite = savedComposite;
}

void TestTrailPixels()
{
	// Heights 10 at 0.5 a lepton rise 5: (64, 64, 10) is (0, 7 - 5) and
	// (96, 32, 10) is (7, 2); both at depth -2 - 5. The line (0, 2) to
	// (7, 2) at the trail's Value 128 in its Color: depths 0x8000 - 2 - 7
	// = 32759.
	Reset();
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = screen;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	depthWords.At(0, 2) = 32759;
	depthWords.At(1, 2) = 32760;
	int const before = LineTrail::Array.Count;
	{
		LineTrail trail;
		trail.Color = Colour;
		trail.ActiveSlot = 0;
		trail.Trails[0].Position = CoordStruct{64, 64, 10};
		trail.Trails[0].Value = 128;
		trail.Trails[1].Position = CoordStruct{96, 32, 10};
		trail.Draw();
	}
	LineTrail::Array.Count = before;
	TacticalClass::HeightToPixelFactor = savedFactor;
	DSurface::Composite = savedComposite;
	CheckIs("pixels: (0, 2) hidden at -7", Pixel(0, 2), 0);
	CheckIs("pixels: (1, 2)", Pixel(1, 2), OnBlack);
	CheckIs("pixels: (6, 2)", Pixel(6, 2), OnBlack);
	Check("pixels: x 1 to 6", OnlyThese({{1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2}, {6, 2}}));
}

} // namespace

int main()
{
	static TacticalClass tactical;
	tactical.TacticalPos = Point2D{0, 0};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 16, 16};
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
	screen = new BSurface(16, 16);

	TestRow();
	TestGates();
	TestOrigin();
	TestColumn();
	TestDepthMajor();
	TestRing();
	TestClip();
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TestWalk();
	DSurface::ViewBounds = RectangleStruct{0, 0, 16, 16};
	TestTrailPixels();

	delete screen;
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
