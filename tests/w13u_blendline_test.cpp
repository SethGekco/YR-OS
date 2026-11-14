// The owner-drawn dialogs' blended line (wave 13b, upper range): drawn
// from its left end, level and upright lines with both ends, slanted ones
// stepped along the longer axis and one pixel short of the right end; the
// low byte on a byte surface, the colour blended at the low byte of alpha
// on a 16-bit one (the weights left in BlendAlpha / BlendInverse); false
// when the surface cannot be locked. Expected values by hand from the
// disassembly (the 5-6-5 masks of InitUIColorShifts' usual display).
// The bevel built of those lines: its rings, the overlaps decided by the
// order of the sides, light and dark swapped when sunken, each side's
// alpha.
// VERIFIES 0x620050
// VERIFIES 0x6205D0
#include "graphics/surface.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstring>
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

constexpr int Side = 8;

// A surface over a byte block; Lock answers the point's address, null
// when refused.
struct Canvas : Surface
{
	explicit Canvas(int bytes) : Surface(Side, Side), Bytes(bytes), Block(Side * Side * bytes, 0) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockedAt = Point2D{x, y};
		if (Refuse) {
			return nullptr;
		}
		return Block.data() + (y * Side + x) * Bytes;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return Bytes; }
	int GetPitch() const override { return Side * Bytes; }
	unsigned At(int x, int y) const
	{
		if (Bytes == 1) {
			return Block[static_cast<std::size_t>(y * Side + x)];
		}
		unsigned short value;
		std::memcpy(&value, Block.data() + (y * Side + x) * 2, 2);
		return value;
	}
	// The pixels that are not zero, row by row.
	std::vector<Point2D> Drawn() const
	{
		std::vector<Point2D> points;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				if (At(x, y) != 0) {
					points.push_back(Point2D{x, y});
				}
			}
		}
		return points;
	}
	void Clear() { std::fill(Block.begin(), Block.end(), 0); }
	int Bytes;
	std::vector<unsigned char> Block;
	int Locks = 0;
	int Unlocks = 0;
	Point2D LockedAt{};
	bool Refuse = false;
};

bool Same(std::vector<Point2D> const & got, std::vector<Point2D> const & expected)
{
	if (got.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < got.size(); ++i) {
		if (got[i].X != expected[i].X || got[i].Y != expected[i].Y) {
			return false;
		}
	}
	return true;
}

bool Line(Canvas & canvas, Point2D start, Point2D end, unsigned color = 0x1A7, int alpha = 0x80)
{
	canvas.Clear();
	return OwnerDraw::DrawBlendedLine(&canvas, &start, &end, color, alpha);
}

void TestBytes()
{
	Canvas canvas(1);
	// Level: from the left end, both ends, the colour's low byte.
	Check("level: drawn", Line(canvas, Point2D{5, 2}, Point2D{1, 2}));
	Check("level: locked at the left end", canvas.LockedAt.X == 1 && canvas.LockedAt.Y == 2 && canvas.Unlocks == 1);
	Check("level: x 1 to 5", Same(canvas.Drawn(), {{1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2}}) && canvas.At(3, 2) == 0xA7);
	// Upright, down and up: both ends; `start` is the left end.
	Line(canvas, Point2D{3, 1}, Point2D{3, 4});
	Check("upright down: rows 1 to 4", Same(canvas.Drawn(), {{3, 1}, {3, 2}, {3, 3}, {3, 4}})
		&& canvas.LockedAt.Y == 1);
	Line(canvas, Point2D{3, 4}, Point2D{3, 1});
	Check("upright up: rows 4 to 1", Same(canvas.Drawn(), {{3, 1}, {3, 2}, {3, 3}, {3, 4}})
		&& canvas.LockedAt.Y == 4);
	// Along x: four of the five columns.
	Line(canvas, Point2D{0, 0}, Point2D{4, 2});
	Check("along x", Same(canvas.Drawn(), {{0, 0}, {1, 0}, {2, 1}, {3, 1}}));
	Line(canvas, Point2D{4, 2}, Point2D{0, 0});
	Check("along x, from the end", Same(canvas.Drawn(), {{0, 0}, {1, 0}, {2, 1}, {3, 1}}) && canvas.LockedAt.X == 0);
	Line(canvas, Point2D{0, 3}, Point2D{4, 1});
	Check("along x, upward", Same(canvas.Drawn(), {{2, 2}, {3, 2}, {0, 3}, {1, 3}}));
	// Along y: four of the five rows.
	Line(canvas, Point2D{0, 0}, Point2D{2, 4});
	Check("along y", Same(canvas.Drawn(), {{0, 0}, {0, 1}, {1, 2}, {1, 3}}));
	Line(canvas, Point2D{0, 4}, Point2D{2, 0});
	Check("along y, upward", Same(canvas.Drawn(), {{1, 1}, {1, 2}, {0, 3}, {0, 4}}));
	// A diagonal steps along y.
	Line(canvas, Point2D{1, 1}, Point2D{4, 4});
	Check("diagonal", Same(canvas.Drawn(), {{1, 1}, {2, 2}, {3, 3}}));
	// Refused: false, nothing drawn, not unlocked.
	canvas.Refuse = true;
	int const unlocks = canvas.Unlocks;
	Check("refused: false", !Line(canvas, Point2D{0, 0}, Point2D{4, 0}) && canvas.Drawn().empty()
		&& canvas.Unlocks == unlocks);
}

void TestWords()
{
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
	OwnerDraw::BlendAlpha = 0;
	OwnerDraw::BlendInverse = 0;
	Canvas canvas(2);
	// White at 0x80 over black: red 0x7C00 cut to 0x7800, green 0x3F0 cut
	// to 0x3E0, blue 0xF: 0x7BEF. Only the low byte of alpha counts.
	Line(canvas, Point2D{5, 2}, Point2D{1, 2}, 0x1FFFF, 0x180);
	Check("16-bit level: x 1 to 5", Same(canvas.Drawn(), {{1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2}}));
	Check("16-bit level: blended", canvas.At(1, 2) == 0x7BEF && canvas.At(5, 2) == 0x7BEF);
	Check("16-bit: the weights kept", OwnerDraw::BlendAlpha == 0x80 && OwnerDraw::BlendInverse == 0x7F);
	// Over an old pixel: red 0xF800 at 0x40 with 0x0841 under it at 0xBF:
	// red (0xF800 * 0x40 + 0x0800 * 0xBF) >> 8 = 0x43F8 -> 0x4000; green
	// (0x0040 * 0xBF) >> 8 = 0x2F -> 0x20; blue (1 * 0xBF) >> 8 = 0.
	canvas.Clear();
	std::memcpy(canvas.Block.data() + (3 * Side + 2) * 2, "\x41\x08", 2);
	Point2D const start{2, 0};
	Point2D const end{2, 3};
	OwnerDraw::DrawBlendedLine(&canvas, &start, &end, 0xF800, 0x40);
	Check("16-bit upright: over black", canvas.At(2, 0) == 0x3800 && canvas.At(2, 2) == 0x3800);
	Check("16-bit upright: over a pixel", canvas.At(2, 3) == 0x4020);
	// Along x and y on words: the same pixels as on bytes; white at 0xFF
	// over black is 0xF000 | 0x7C0 | 0x1E.
	Line(canvas, Point2D{0, 0}, Point2D{4, 2}, 0xFFFF, 0xFF);
	Check("16-bit along x", Same(canvas.Drawn(), {{0, 0}, {1, 0}, {2, 1}, {3, 1}}) && canvas.At(2, 1) == 0xF7DE);
	Line(canvas, Point2D{0, 0}, Point2D{2, 4}, 0xFFFF, 0xFF);
	Check("16-bit along y", Same(canvas.Drawn(), {{0, 0}, {0, 1}, {1, 2}, {1, 3}}));
}

void TestBevel()
{
	// Rectangle (1, 1, 6, 5). Ring 0: top x 1..5 at y 1, bottom x 1..6 at
	// y 5, left y 2..5 at x 1 (over the bottom's (1, 5)), right y 1..4 at
	// x 6. Ring 1: top x 2..4 at y 2, bottom x 2..5 at y 4, left y 3..4 at
	// x 2, right y 2..3 at x 5. On bytes over 0x55: light 0xFF, dark 0.
	Canvas canvas(1);
	std::fill(canvas.Block.begin(), canvas.Block.end(), 0x55);
	RectangleStruct const rect{1, 1, 6, 5};
	OwnerDraw::DrawBlendedBevel(&canvas, &rect, true, 2, 0x10, 0x20, 0x30, 0x40);
	char const * const expected[Side] = {
		"........",
		".LLLLLD.",
		".LLLLDD.",
		".LL..DD.",
		".LLDDDD.",
		".LDDDDD.",
		"........",
		"........",
	};
	bool same = true;
	for (int y = 0; y < Side; ++y) {
		for (int x = 0; x < Side; ++x) {
			unsigned const want = expected[y][x] == 'L' ? 0xFF : expected[y][x] == 'D' ? 0x00 : 0x55;
			same = same && canvas.At(x, y) == want;
		}
	}
	Check("bevel: two raised rings", same);
	Check("bevel: eight lines", canvas.Locks == 8 && canvas.Unlocks == 8);
	// Sunken, one ring: the dark sides light.
	std::fill(canvas.Block.begin(), canvas.Block.end(), 0x55);
	OwnerDraw::DrawBlendedBevel(&canvas, &rect, false, 1, 0x10, 0x20, 0x30, 0x40);
	Check("bevel sunken: top dark, right light", canvas.At(3, 1) == 0 && canvas.At(1, 3) == 0 && canvas.At(6, 3) == 0xFF
		&& canvas.At(4, 5) == 0xFF && canvas.At(1, 5) == 0 && canvas.At(2, 2) == 0x55);
	// No rings: nothing.
	int const locks = canvas.Locks;
	OwnerDraw::DrawBlendedBevel(&canvas, &rect, true, 0, 0, 0, 0, 0);
	Check("bevel: no rings", canvas.Locks == locks);

	// Each side's alpha, white over black on words: 0x40 0x39E7, 0x80
	// 0x7BEF, 0xC0 0xBDF7, 0xFF 0xF7DE.
	Canvas words(2);
	OwnerDraw::DrawBlendedBevel(&words, &rect, true, 1, 0x40, 0x80, 0x00, 0x00);
	Check("bevel alpha: top and left", words.At(3, 1) == 0x7BEF && words.At(1, 3) == 0x39E7 && words.At(6, 3) == 0);
	words.Clear();
	OwnerDraw::DrawBlendedBevel(&words, &rect, false, 1, 0x00, 0x00, 0xC0, 0xFF);
	Check("bevel alpha: right and bottom", words.At(6, 3) == 0xBDF7 && words.At(4, 5) == 0xF7DE && words.At(3, 1) == 0);
}

} // namespace

int main()
{
	TestBytes();
	TestWords();
	TestBevel();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
