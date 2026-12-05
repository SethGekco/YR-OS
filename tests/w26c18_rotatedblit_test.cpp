// RotatedBlit::Draw (wave 26, w26c18): a picture drawn turned and scaled
// onto an 8-bit surface.
// VERIFIES 0x6B8F00
//
// Expected values: the quarter turns (angles 0 and 64 at scale 256) by
// hand from the disassembly; the other turns from a small Python model
// of the disassembly (the corners from the tables read out of the
// executable, then the two Bresenham walks), printed as the pictures
// below. The tables' first entries and quarter points checked by hand
// against the bytes at 0x84026C and 0x84066C.
#include "core/basicstructures.h"
#include "graphics/rotatedblit.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <string>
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

std::vector<std::string> Log;

// An 8-bit surface that logs its locks and counts the pitch asked for.
struct Logged : BSurface
{
	Logged(int width, int height) : BSurface(width, height, 1, nullptr)
	{
		std::memset(Buffer.Block, 0, static_cast<std::size_t>(width * height));
	}
	void * Lock(int x, int y) override
	{
		Log.push_back("lock " + std::to_string(x) + "," + std::to_string(y));
		// The pixel's address without asking the pitch (BSurface's Lock
		// asks it).
		return static_cast<unsigned char *>(Buffer.Block) + y * GetWidth() + x;
	}
	bool Unlock() override
	{
		Log.push_back("unlock");
		return BSurface::Unlock();
	}
	int GetPitch() const override
	{
		++Pitches;
		return BSurface::GetPitch();
	}
	unsigned char At(int x, int y) const
	{
		return static_cast<unsigned char const *>(Buffer.Block)[y * GetWidth() + x];
	}
	mutable int Pitches = 0;
};

// The picture 4 x 3, pixels 1 to 12 row by row.
unsigned char const Pixels[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

RotatedBlit::Image Picture()
{
	RotatedBlit::Image image;
	image.Width = 4;
	image.Height = 3;
	image.Pixels = Pixels;
	return image;
}

std::string Joined()
{
	std::string out;
	for (std::string const & line : Log) {
		out += line + "; ";
	}
	Log.clear();
	return out;
}

void TestTables()
{
	Check("tables: sine 0, 64, 128, 192", RotatedBlit::Sine[0] == 0 && RotatedBlit::Sine[64] == 255
		&& RotatedBlit::Sine[128] == 0 && RotatedBlit::Sine[192] == -255 && RotatedBlit::Sine[255] == -7);
	Check("tables: cosine 0, 64, 128, 192", RotatedBlit::Cosine[0] == 256 && RotatedBlit::Cosine[64] == 0
		&& RotatedBlit::Cosine[128] == -255 && RotatedBlit::Cosine[192] == 0 && RotatedBlit::Cosine[255] == 255);
}

// Angle 0, scale 256, centre (10, 10), a 6 x 4 picture (pixel (c, r) =
// 10 r + c + 1): corners (13, 8), (13, 12), (7, 8); the first edge
// straight down (4 long), the second left (6): picture row max(0, r - 1)
// in dest column 13 - r, its column max(0, k - 1) at row 8 + k (the
// first column and row taken twice, the last ones never: quirk).
void TestAngleZero()
{
	unsigned char pixels[24];
	for (int r = 0; r < 6; ++r) {
		for (int c = 0; c < 4; ++c) {
			pixels[r * 4 + c] = static_cast<unsigned char>(10 * r + c + 1);
		}
	}
	RotatedBlit::Image image;
	image.Width = 4;
	image.Height = 6;
	image.Pixels = pixels;
	Logged dest(16, 16);
	Point2D const centre{10, 10};
	Log.clear();
	RotatedBlit::Draw(&dest, &image, &centre, 256, 0);
	Check("angle 0: locked at (0, 0) and unlocked", Joined() == "lock 0,0; unlock; ");
	if constexpr (!Fixes::Enabled) {
		Check("angle 0: the pitch asked three times", dest.Pitches == 3);
	}
	bool ok = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			unsigned char expected = 0;
			int const r = 13 - x;
			int const k = y - 8;
			if (r >= 0 && r < 6 && k >= 0 && k < 4) {
				expected = pixels[(r > 0 ? r - 1 : 0) * 4 + (k > 0 ? k - 1 : 0)];
			}
			if (dest.At(x, y) != expected) {
				std::printf("  (%d, %d): %d, expected %d\n", x, y, dest.At(x, y), expected);
				ok = false;
			}
		}
	}
	Check("angle 0: turned a quarter, the first row and column twice", ok);
	// The angle's low byte only: 256 is 0.
	Logged again(16, 16);
	RotatedBlit::Draw(&again, &image, &centre, 256, 256);
	Check("angle 256: as 0", std::memcmp(again.Buffer.Block, dest.Buffer.Block, 256) == 0);
}

// Angle 64 (sine 255, cosine 0), scale 256, centre (8, 8), the 4 x 3
// picture: half sizes 512 and 384, so b = 510, c = -383 (sar), f = 382:
// corners (6, 6), (9, 6), (6, 9): the first edge across (3), the second
// down (3): the picture upright, 3 x 3. Columns: the error +4 against 3
// gives 0, 1, 2; rows: +3 against 3 gives 0, 0, 1 (the first row twice,
// the last never). A zero pixel leaves the surface alone.
void TestAngleQuarter()
{
	unsigned char pixels[12] = {1, 2, 3, 4, 5, 0, 7, 8, 9, 10, 11, 12};
	RotatedBlit::Image image;
	image.Width = 4;
	image.Height = 3;
	image.Pixels = pixels;
	Logged dest(16, 16);
	std::memset(dest.Buffer.Block, 0xEE, 256);
	Point2D const centre{8, 8};
	RotatedBlit::Draw(&dest, &image, &centre, 256, 64);
	int const rows[3] = {0, 0, 1};
	bool ok = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			unsigned char expected = 0xEE;
			if (x >= 6 && x < 9 && y >= 6 && y < 9) {
				unsigned char const pixel = pixels[rows[y - 6] * 4 + (x - 6)];
				if (pixel != 0) {
					expected = pixel;
				}
			}
			if (dest.At(x, y) != expected) {
				std::printf("  (%d, %d): %d, expected %d\n", x, y, dest.At(x, y), expected);
				ok = false;
			}
		}
	}
	Check("angle 64: upright, squeezed, the zero pixel see-through", ok);
}

struct ModelCase
{
	int Angle;
	int Scale;
	char const * Rows[16];
};

// From the Python model: centre (8, 8), the 4 x 3 picture, a 16 x 16
// surface; 'a' is pixel 1.
ModelCase const Cases[] = {
	{32, 256, {
		"................",
		"................",
		"................",
		"................",
		"................",
		"......ea........",
		"......fb........",
		"......fgc.......",
		".......gc.......",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
	}},
	{48, 300, {
		"................",
		"................",
		"................",
		"................",
		"................",
		"......aabb......",
		"......aabb......",
		"......eeff......",
		".........g......",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
	}},
	{80, 300, {
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		"........c.......",
		".....aabc.......",
		".....aabg.......",
		".....eeff.......",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
	}},
	{160, 384, {
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		"........g.......",
		"......ccgf......",
		"......ccbfe.....",
		".......bbae.....",
		"........aae.....",
		"........aa......",
		"................",
		"................",
		"................",
		"................",
	}},
	{224, 200, {
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
		".........a......",
		".........b......",
		".........b......",
		"................",
		"................",
		"................",
		"................",
		"................",
		"................",
	}},
};

void TestModelCases()
{
	RotatedBlit::Image const image = Picture();
	Point2D const centre{8, 8};
	for (ModelCase const & test : Cases) {
		Logged dest(16, 16);
		RotatedBlit::Draw(&dest, &image, &centre, test.Scale, test.Angle);
		bool ok = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				char const want = test.Rows[y][x];
				unsigned char const expected = want == '.' ? 0 : static_cast<unsigned char>(want - 'a' + 1);
				if (dest.At(x, y) != expected) {
					std::printf("  angle %d: (%d, %d) %d, expected %d\n", test.Angle, x, y, dest.At(x, y), expected);
					ok = false;
				}
			}
		}
		char what[64];
		std::snprintf(what, sizeof what, "model: angle %d scale %d", test.Angle, test.Scale);
		Check(what, ok);
	}
	Log.clear();
}

// The walk stops at a row that starts before the first byte: angle 0,
// centre (-1, 2) puts the first corner at (2, 0); the rows go left, the
// fourth would start at -1.
void TestStop()
{
	unsigned char pixels[24];
	for (int i = 0; i < 24; ++i) {
		pixels[i] = static_cast<unsigned char>(i + 1);
	}
	RotatedBlit::Image image;
	image.Width = 4;
	image.Height = 6;
	image.Pixels = pixels;
	Logged dest(16, 16);
	Point2D const centre{-1, 2};
	Log.clear();
	RotatedBlit::Draw(&dest, &image, &centre, 256, 0);
	bool ok = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			unsigned char expected = 0;
			int const r = 2 - x;
			if (r >= 0 && r < 3 && y < 4) {
				expected = pixels[(r > 0 ? r - 1 : 0) * 4 + (y > 0 ? y - 1 : 0)];
			}
			ok = ok && dest.At(x, y) == expected;
		}
	}
	Check("stop: three rows, then the start before the first byte", ok);
	Check("stop: unlocked", Joined() == "lock 0,0; unlock; ");

	// The first corner's offset already negative: nothing drawn, the lock
	// and unlock still made.
	Logged none(16, 16);
	Point2D const above{10, 1};
	RotatedBlit::Draw(&none, &image, &above, 256, 0);
	bool empty = true;
	for (int i = 0; i < 256; ++i) {
		empty = empty && static_cast<unsigned char const *>(none.Buffer.Block)[i] == 0;
	}
	Check("negative start: nothing drawn", empty);
	Check("negative start: locked and unlocked", Joined() == "lock 0,0; unlock; ");
}

// The pitch asked again for each side turned negative (angle 160: both
// of the first edge's and the second's down side).
void TestPitches()
{
	if constexpr (!Fixes::Enabled) {
		RotatedBlit::Image const image = Picture();
		Logged dest(16, 16);
		Point2D const centre{8, 8};
		RotatedBlit::Draw(&dest, &image, &centre, 384, 160);
		Check("pitches: two, two negative, the offset's", dest.Pitches == 5);
	}
}

// FIX RotatedBlitBound: angle 64 at the bottom edge of a 16 x 8 surface:
// rows 6 and 7 drawn, the third (row 8) past the surface not written.
void TestBound()
{
	if constexpr (Fixes::Enabled) {
		unsigned char pixels[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
		RotatedBlit::Image image;
		image.Width = 4;
		image.Height = 3;
		image.Pixels = pixels;
		Logged dest(16, 8);
		Point2D const centre{8, 8};
		RotatedBlit::Draw(&dest, &image, &centre, 256, 64);
		Check("fix: the rows inside", dest.At(6, 6) == 1 && dest.At(8, 7) == 3 && dest.At(7, 5) == 0);
	}
}

} // namespace

int main()
{
	TestTables();
	TestAngleZero();
	TestAngleQuarter();
	TestModelCases();
	TestStop();
	TestPitches();
	TestBound();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c18_rotatedblit: all passed\n");
	return 0;
}
