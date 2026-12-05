// PCX::BlitMasked (wave 26, w26c18): a part of a picture blended onto a
// 16-bit surface through an 8-bit mask.
// VERIFIES 0x6BA690
//
// Expected values by hand from the disassembly: which part of the picture
// lands where (the cut, the centring, the slide), the lock order and its
// failures, the palette packed with the Drawing shifts. The blended pixel
// comes from a small model of the executable's per-channel formula in
// this file (Blend), checked by hand at w = 0, 128 and 255 for one pixel.
#include "convert/bytepalette.h"
#include "core/basicstructures.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdio>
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

// A BSurface that logs its locks and unlocks and can refuse a lock.
struct Logged : BSurface
{
	Logged(char const * name, int width, int height, int bytes) : BSurface(width, height, bytes, nullptr), Name(name) {}
	void * Lock(int x, int y) override
	{
		Log.push_back("lock " + Name);
		if (Refuse) {
			return nullptr;
		}
		return BSurface::Lock(x, y);
	}
	bool Unlock() override
	{
		Log.push_back("unlock " + Name);
		return BSurface::Unlock();
	}
	std::string Name;
	bool Refuse = false;
};

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
}

// The model: (colour * w + old * (255 - w)) >> 8 per channel, red and
// green kept to their masks.
unsigned short Blend(unsigned color, unsigned old, unsigned w)
{
	unsigned const inv = 255 - w;
	unsigned const r = (((0xF800u & color) * w + (0xF800u & old) * inv) >> 8) & 0xF800u;
	unsigned const g = (((0x07E0u & color) * w + (0x07E0u & old) * inv) >> 8) & 0x07E0u;
	unsigned const b = ((0x001Fu & color) * w + (0x001Fu & old) * inv) >> 8;
	return static_cast<unsigned short>(r | g | b);
}

unsigned short & Pixel16(BSurface & surface, int x, int y)
{
	unsigned short * const bits = static_cast<unsigned short *>(surface.Buffer.Block);
	return bits[y * surface.GetWidth() + x];
}

unsigned char & Pixel8(BSurface & surface, int x, int y)
{
	unsigned char * const bits = static_cast<unsigned char *>(surface.Buffer.Block);
	return bits[y * surface.GetWidth() + x];
}

// A 16-bit picture whose pixel (x, y) is 0x0800 * x + 0x20 * y + 1 and a
// mask of `weight` everywhere.
void Fill16(BSurface & picture, BSurface & mask, unsigned char weight)
{
	for (int y = 0; y < picture.GetHeight(); ++y) {
		for (int x = 0; x < picture.GetWidth(); ++x) {
			Pixel16(picture, x, y) = static_cast<unsigned short>(0x0800 * x + 0x20 * y + 1);
			Pixel8(mask, x, y) = weight;
		}
	}
}

unsigned short Source(int x, int y)
{
	return static_cast<unsigned short>(0x0800 * x + 0x20 * y + 1);
}

void Clear(BSurface & dest, unsigned short value)
{
	for (int y = 0; y < dest.GetHeight(); ++y) {
		for (int x = 0; x < dest.GetWidth(); ++x) {
			Pixel16(dest, x, y) = value;
		}
	}
}

// Every pixel of `dest` is either inside the part drawn (picture pixel
// (sx + dx, sy + dy) at (tx + dx, ty + dy), dx < w, dy < h) blended at
// `weight`, or `old`.
bool Drawn(BSurface & dest, int tx, int ty, int sx, int sy, int w, int h, unsigned weight, unsigned short old)
{
	for (int y = 0; y < dest.GetHeight(); ++y) {
		for (int x = 0; x < dest.GetWidth(); ++x) {
			bool const inside = x >= tx && x < tx + w && y >= ty && y < ty + h;
			unsigned short const expected = inside ? Blend(Source(sx + x - tx, sy + y - ty), old, weight) : old;
			if (Pixel16(dest, x, y) != expected) {
				std::printf("  (%d, %d): %04X, expected %04X\n", x, y, Pixel16(dest, x, y), expected);
				return false;
			}
		}
	}
	return true;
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

void TestModel()
{
	// By hand: 0xFFFF over 0 at 255: red (0xF800 * 255) >> 8 = 0xF708,
	// kept 0xF000; green (0x7E0 * 255) >> 8 = 0x7D8, kept 0x7C0; blue
	// (0x1F * 255) >> 8 = 0x1E: 0xF7DE. At 0 everything from the old.
	Check("model: 255", Blend(0xFFFF, 0, 255) == 0xF7DE);
	Check("model: 0", Blend(0xFFFF, 0x1234, 0) == Blend(0x1234, 0xFFFF, 255));
	// At 128 over 0: red (0xF800 * 128) >> 8 = 0x7C00, kept 0x7800; green
	// 0x3F0, kept 0x3E0; blue 0xF: 0x7BEF.
	Check("model: 128", Blend(0xFFFF, 0, 128) == 0x7BEF);
}

// No palette, the picture inside the rectangle: drawn whole at its corner.
void TestWhole()
{
	Logged dest("dest", 20, 12, 2);
	Logged picture("picture", 5, 4, 2);
	Logged mask("mask", 5, 4, 1);
	Clear(dest, 0x0841);
	Fill16(picture, mask, 128);
	RectangleStruct const rect{3, 2, 10, 8};
	Log.clear();
	bool const ok = PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0);
	Check("whole: true", ok);
	Check("whole: the locks and unlocks in order",
		Joined() == "lock dest; lock picture; lock mask; unlock dest; unlock picture; unlock mask; ");
	Check("whole: drawn at the corner", Drawn(dest, 3, 2, 0, 0, 5, 4, 128, 0x0841));
	Check("whole: the last weights stored", OwnerDraw::BlendAlpha == 128 && OwnerDraw::BlendInverse == 127);

	// Centred: 10 - 5 = 5 over, 2 to the left (toward zero), 8 - 4: 2 down.
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 1, 0, 0);
	Check("whole centred: moved by half the room", Drawn(dest, 5, 4, 0, 0, 5, 4, 128, 0));
}

// A bigger picture: cut at the right and bottom, or centred.
void TestCut()
{
	Logged dest("dest", 16, 10, 2);
	Logged picture("picture", 9, 8, 2);
	Logged mask("mask", 9, 8, 1);
	Fill16(picture, mask, 255);
	RectangleStruct const rect{2, 1, 4, 3};
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0);
	Check("cut: the top left 4 x 3", Drawn(dest, 2, 1, 0, 0, 4, 3, 255, 0));
	// Centred: 5 columns over (3 off the left, 2 off the right), 5 rows
	// (3 off the top, 2 off the bottom).
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 1, 0, 0);
	Check("cut centred: the odd pixel cut at the left and top", Drawn(dest, 2, 1, 3, 3, 4, 3, 255, 0));
	// Slid: from column 4 and row 2 (the part keeps its size).
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 4, 2);
	Check("cut slid: from (4, 2)", Drawn(dest, 2, 1, 4, 2, 4, 3, 255, 0));
	// Centred and slid to no further than the centring: kept centred.
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 1, 3, 1);
	Check("cut centred, slide not further: centred", Drawn(dest, 2, 1, 3, 3, 4, 3, 255, 0));
	// Slid past the centring: from (5, 4).
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 1, 5, 4);
	Check("cut centred, slid further", Drawn(dest, 2, 1, 5, 4, 4, 3, 255, 0));
}

// The mask: 0 leaves the pixel, others blend.
void TestMask()
{
	Logged dest("dest", 8, 4, 2);
	Logged picture("picture", 3, 1, 2);
	Logged mask("mask", 3, 1, 1);
	Fill16(picture, mask, 0);
	Pixel8(mask, 1, 0) = 200;
	Pixel8(mask, 2, 0) = 1;
	Clear(dest, 0x5555);
	RectangleStruct const rect{2, 2, 3, 1};
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0);
	Check("mask: 0 skipped", Pixel16(dest, 2, 2) == 0x5555);
	Check("mask: 200 and 1 blended", Pixel16(dest, 3, 2) == Blend(Source(1, 0), 0x5555, 200)
		&& Pixel16(dest, 4, 2) == Blend(Source(2, 0), 0x5555, 1));
	Check("mask: the weights of the last blended pixel", OwnerDraw::BlendAlpha == 1 && OwnerDraw::BlendInverse == 254);
	Check("mask: nothing else", Pixel16(dest, 1, 2) == 0x5555 && Pixel16(dest, 5, 2) == 0x5555);
}

// The palette: the picture 8-bit, its colours packed 5-6-5.
void TestPalette()
{
	Logged dest("dest", 6, 3, 2);
	Logged picture("picture", 3, 2, 1);
	Logged mask("mask", 3, 2, 1);
	BytePalette palette;
	palette[0] = ColorStruct{255, 255, 255};
	palette[7] = ColorStruct{0xF8, 0x84, 0x10};   // 0xFC22: 0x1F << 11, 0x21 << 5, 2
	palette[200] = ColorStruct{0x0F, 0xFF, 0x07}; // 0x0FE0: 1 << 11, 0x3F << 5, 0
	for (int y = 0; y < 2; ++y) {
		for (int x = 0; x < 3; ++x) {
			Pixel8(picture, x, y) = static_cast<unsigned char>((x + y) % 2 == 0 ? 7 : 200);
			Pixel8(mask, x, y) = 255;
		}
	}
	Pixel8(mask, 2, 1) = 0;
	Clear(dest, 0);
	RectangleStruct const rect{1, 1, 3, 2};
	Log.clear();
	Check("palette: true", PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, &palette, 0, 0, 0));
	Check("palette: the locks", Joined() == "lock dest; lock picture; lock mask; unlock dest; unlock picture; unlock mask; ");
	Check("palette: index 7 packed and blended", Pixel16(dest, 1, 1) == Blend(0xFC22, 0, 255)
		&& Pixel16(dest, 3, 1) == Blend(0xFC22, 0, 255) && Pixel16(dest, 2, 2) == Blend(0xFC22, 0, 255));
	Check("palette: index 200", Pixel16(dest, 2, 1) == Blend(0x0FE0, 0, 255) && Pixel16(dest, 1, 2) == Blend(0x0FE0, 0, 255));
	Check("palette: mask 0 kept", Pixel16(dest, 3, 2) == 0);
	// The shifts read for the packing: blue left 11, red right 8 (nothing
	// left of red).
	Drawing::BlueShiftLeft = 11;
	Drawing::RedShiftRight = 8;
	Clear(dest, 0);
	PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, &palette, 0, 0, 0);
	Check("palette: packed with the shifts of the day", Pixel16(dest, 1, 1) == Blend(0x1000 | 0x0420, 0, 255));
	Set565();
}

// The locks that fail.
void TestLockFailures()
{
	Logged dest("dest", 6, 3, 2);
	Logged picture("picture", 3, 2, 2);
	Logged mask("mask", 3, 2, 1);
	RectangleStruct const rect{0, 0, 3, 2};
	dest.Refuse = true;
	Log.clear();
	Check("dest refused: false", !PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0));
	Check("dest refused: nothing else locked", Joined() == "lock dest; ");
	dest.Refuse = false;
	picture.Refuse = true;
	Check("picture refused: false", !PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0));
	Check("picture refused: dest unlocked", Joined() == "lock dest; lock picture; unlock dest; ");
	BytePalette palette;
	Check("picture refused with a palette: false", !PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, &palette, 0, 0, 0));
	Check("picture refused with a palette: dest unlocked", Joined() == "lock dest; lock picture; unlock dest; ");
	picture.Refuse = false;
	// An empty part (a rectangle of width -1: the whole width cut, no
	// column left): the mask never read, its refusal not seen, all three
	// unlocked, true.
	mask.Refuse = true;
	if constexpr (!Fixes::Enabled) {
		RectangleStruct const none{0, 0, -1, 2};
		Check("mask refused, nothing drawn: true",
			PCX::Instance.BlitMasked(&none, &dest, &picture, &mask, nullptr, 0, 0, 0));
		Check("mask refused, nothing drawn: unlocked",
			Joined() == "lock dest; lock picture; lock mask; unlock dest; unlock picture; unlock mask; ");
	} else {
		// FIX PCXMaskLock: false, the others unlocked.
		Check("fix: mask refused: false", !PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0));
		Check("fix: mask refused: the others unlocked",
			Joined() == "lock dest; lock picture; lock mask; unlock dest; unlock picture; ");
	}
}

// FIX PCXMaskBound: a rectangle past the surface's edge.
void TestBound()
{
	if constexpr (Fixes::Enabled) {
		Logged dest("dest", 4, 3, 2);
		Logged picture("picture", 3, 2, 2);
		Logged mask("mask", 3, 2, 1);
		Fill16(picture, mask, 255);
		Clear(dest, 0);
		RectangleStruct const rect{2, 2, 3, 2};
		PCX::Instance.BlitMasked(&rect, &dest, &picture, &mask, nullptr, 0, 0, 0);
		Check("fix: only the pixels inside", Drawn(dest, 2, 2, 0, 0, 2, 1, 255, 0));
	}
}

} // namespace

int main()
{
	Set565();
	TestModel();
	TestWhole();
	TestCut();
	TestMask();
	TestPalette();
	TestLockFailures();
	TestBound();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c18_blitmasked: all passed\n");
	return 0;
}
