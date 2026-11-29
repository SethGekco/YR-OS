// PCX pictures from memory (wave 25a): Load_Bitmap caches an 8-bit BMP
// held in memory as a surface; TileToSurface fills a rectangle with a
// surface repeated.
// VERIFIES 0x6B9740
// VERIFIES 0x6BA3E0
//
// Expected values by hand from the disassembly, worked in the comments.
// Colours are packed 5-6-5 (the Drawing shifts set below): blue >> 3,
// green >> 2 << 5, red >> 3 << 11.
#include "ui/pcx.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"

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

void Put32(std::vector<unsigned char> & to, std::size_t at, unsigned value)
{
	to[at] = static_cast<unsigned char>(value);
	to[at + 1] = static_cast<unsigned char>(value >> 8);
	to[at + 2] = static_cast<unsigned char>(value >> 16);
	to[at + 3] = static_cast<unsigned char>(value >> 24);
}

// An 8-bit BMP file: the 14-byte file header, the 40-byte info header,
// `colors` quads (B, G, R, 0) and the pixel bytes; bfOffBits and bfSize
// as a writer sets them.
std::vector<unsigned char> Bitmap(int width, int height, std::vector<unsigned char> const & quads,
	std::vector<unsigned char> const & pixels)
{
	unsigned const colors = static_cast<unsigned>(quads.size() / 4);
	std::vector<unsigned char> file(0x36);
	file[0] = 'B';
	file[1] = 'M';
	unsigned const offBits = 0x36 + colors * 4;
	Put32(file, 0x02, offBits + static_cast<unsigned>(pixels.size()));
	Put32(file, 0x0A, offBits);
	Put32(file, 0x0E, 0x28);
	Put32(file, 0x12, static_cast<unsigned>(width));
	Put32(file, 0x16, static_cast<unsigned>(height));
	file[0x1A] = 1;                 // biPlanes
	file[0x1C] = 8;                 // biBitCount
	Put32(file, 0x2E, colors);      // biClrUsed
	file.insert(file.end(), quads.begin(), quads.end());
	file.insert(file.end(), pixels.begin(), pixels.end());
	return file;
}

// 256 colours (the block's whole room: nothing uninitialized is packed):
// 0 (0x10, 0x20, 0x30) blue, green, red; 1 blue; 2 green; 3 red; the rest
// black but 9, white.
std::vector<unsigned char> Quads()
{
	std::vector<unsigned char> quads(256 * 4, 0);
	unsigned char const first[] = {0x10, 0x20, 0x30, 0, 0xFF, 0, 0, 0, 0, 0xFF, 0, 0, 0, 0, 0xFF, 0};
	std::memcpy(quads.data(), first, sizeof first);
	quads[9 * 4] = quads[9 * 4 + 1] = quads[9 * 4 + 2] = 0xFF;
	return quads;
}

unsigned short const Packed0 = 0x3102; // 0x10 >> 3 = 2, 0x20 >> 2 << 5 = 0x100, 0x30 >> 3 << 11 = 0x3000
unsigned short const Blue = 0x001F;
unsigned short const Green = 0x07E0;
unsigned short const Red = 0xF800;
unsigned short const White = 0xFFFF;

void SetShifts()
{
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
}

unsigned short Pixel16(BSurface * surface, int x, int y)
{
	auto const * const at = static_cast<unsigned short const *>(surface->Lock(0, 0));
	unsigned short const value = at[y * (surface->GetPitch() / 2) + x];
	surface->Unlock();
	return value;
}

void TestLoadBitmap()
{
	SetShifts();
	PCX pcx;

	// Mode 2, 3 x 2: rows (3 & ~3) + 4 = 4 bytes apart, the file's own.
	// The last row of the file (bytes 4..6: 0 1 2) is the picture's top.
	auto file = Bitmap(3, 2, Quads(), {1, 2, 3, 0xAA, 0, 1, 2, 0xBB});
	Check("mode 2: true", pcx.Load_Bitmap("PICTURE.BMP", file.data(), 0, 2));
	PCX::Entry * entry = pcx.Pictures.Find(Wstring("picture.bmp"));
	Check("mode 2: cached in lower case", entry != nullptr && pcx.Pictures.Count == 1);
	if (entry != nullptr) {
		BSurface * const surface = entry->Surface;
		Check("mode 2: 3 x 2, two bytes a pixel", surface->GetWidth() == 3 && surface->GetHeight() == 2
			&& surface->GetBytesPerPixel() == 2 && surface->LockLevel == 0);
		Check("mode 2: the top row packed", Pixel16(surface, 0, 0) == Packed0 && Pixel16(surface, 1, 0) == Blue
			&& Pixel16(surface, 2, 0) == Green);
		Check("mode 2: the bottom row packed", Pixel16(surface, 0, 1) == Blue && Pixel16(surface, 1, 1) == Green
			&& Pixel16(surface, 2, 1) == Red);
		if constexpr (Fixes::Enabled) {
			// FIX PcxBitmapPaletteZeroed: the palette black.
			bool black = true;
			for (int i = 0; i < 256; ++i) {
				black = black && entry->Palette[i].R == 0 && entry->Palette[i].G == 0 && entry->Palette[i].B == 0;
			}
			Check("FIX PcxBitmapPaletteZeroed", black);
		}
	}

	// The same name again (any case): the old entry taken out, one entry.
	BSurface * const old = entry != nullptr ? entry->Surface : nullptr;
	file = Bitmap(3, 1, Quads(), {3, 3, 3, 0});
	Check("again: true", pcx.Load_Bitmap("Picture.Bmp", file.data(), 12345, 2));
	entry = pcx.Pictures.Find(Wstring("picture.bmp"));
	Check("again: one entry, a new surface", pcx.Pictures.Count == 1 && entry != nullptr && entry->Surface != old);
	if (entry != nullptr) {
		Check("again: red", entry->Surface->GetHeight() == 1 && Pixel16(entry->Surface, 2, 0) == Red);
	}

	// Width 4: rows (4 & ~3) + 4 = 8 bytes apart, the file's 4 (quirk kept).
	// The file here carries 16 pixel bytes (bfSize - bfOffBits), so the
	// top row is read from byte 8 (colour 2), not 4 (colour 9).
	file = Bitmap(4, 2, Quads(), {1, 1, 1, 1, 9, 9, 9, 9, 2, 2, 2, 2, 9, 9, 9, 9});
	Check("width 4: true", pcx.Load_Bitmap("wide.bmp", file.data(), 0, 2));
	entry = pcx.Pictures.Find(Wstring("wide.bmp"));
	Check("width 4: two entries", pcx.Pictures.Count == 2 && entry != nullptr);
	if (entry != nullptr) {
		if constexpr (!Fixes::Enabled) {
			Check("width 4: the top row from byte 8", Pixel16(entry->Surface, 0, 0) == Green
				&& Pixel16(entry->Surface, 3, 0) == Green);
		} else {
			// FIX PcxBitmapStride: the file's rows, 4 bytes apart.
			Check("FIX PcxBitmapStride", Pixel16(entry->Surface, 0, 0) == White && Pixel16(entry->Surface, 3, 0) == White);
		}
		Check("width 4: the bottom row from byte 0", Pixel16(entry->Surface, 0, 1) == Blue
			&& Pixel16(entry->Surface, 3, 1) == Blue);
	}

	// Mode 4 (any mode but 2): the index itself, two bytes a pixel along
	// half the pitch (2 * 4 = 8 bytes a row: 4 words).
	file = Bitmap(2, 1, Quads(), {5, 0xFE, 0, 0});
	Check("mode 4: true", pcx.Load_Bitmap("index.bmp", file.data(), 0, 4));
	entry = pcx.Pictures.Find(Wstring("index.bmp"));
	if (entry != nullptr) {
		auto const * const words = static_cast<unsigned short const *>(entry->Surface->Lock(0, 0));
		Check("mode 4: four bytes a pixel", entry->Surface->GetBytesPerPixel() == 4);
		Check("mode 4: the indices", words[0] == 5 && words[1] == 0xFE);
		entry->Surface->Unlock();
	} else {
		Check("mode 4: cached", false);
	}

	// Mode 1: the palette is the colour table's first 768 bytes (B, G, R,
	// 0 quads read as R, G, B triples). Width 0: no pixel is written (any
	// row of a one-byte surface is written past, see below).
	std::vector<unsigned char> quads = Quads();
	file = Bitmap(0, 1, quads, {});
	Check("mode 1: true", pcx.Load_Bitmap("palette.bmp", file.data(), 0, 1));
	entry = pcx.Pictures.Find(Wstring("palette.bmp"));
	if (entry != nullptr) {
		// Entry 0: 0x10 0x20 0x30; entry 1: 0x00 (quad 0's fourth byte),
		// 0xFF 0x00 (quad 1's B and G).
		Check("mode 1: palette 0", entry->Palette[0].R == 0x10 && entry->Palette[0].G == 0x20
			&& entry->Palette[0].B == 0x30);
		Check("mode 1: palette 1", entry->Palette[1].R == 0x00 && entry->Palette[1].G == 0xFF
			&& entry->Palette[1].B == 0x00);
		bool same = true;
		for (int i = 0; i < 256; ++i) {
			same = same && entry->Palette[i].R == quads[i * 3] && entry->Palette[i].G == quads[i * 3 + 1]
				&& entry->Palette[i].B == quads[i * 3 + 2];
		}
		Check("mode 1: the table's first 768 bytes", same);
		Check("mode 1: one byte a pixel", entry->Surface->GetBytesPerPixel() == 1);
	} else {
		Check("mode 1: cached", false);
	}

	// The cache grows and shrinks as ForceLoadFile's does: 120 pictures
	// double the 128 buckets (Count / TableSize reaches 0.8); with 40 left
	// (taken out with KeepSize set, so they do not shrink it) a picture
	// loaded again under its name finds the load (40 - 1) / 256 at most 0.2
	// and the table is halved (0x6BAEF0's test: above MinTableSize 128,
	// KeepSize clear).
	{
		PCX many;
		auto const small = Bitmap(1, 1, Quads(), {1, 0, 0, 0});
		char name[16];
		for (int i = 0; i < 120; ++i) {
			std::snprintf(name, sizeof name, "p%d.bmp", i);
			many.Load_Bitmap(name, small.data(), 0, 2);
		}
		Check("grown: 120, 256 buckets", many.Pictures.Count == 120 && many.Pictures.TableSize == 256);
		many.Pictures.KeepSize = true;
		for (int i = 40; i < 120; ++i) {
			std::snprintf(name, sizeof name, "p%d.bmp", i);
			PCX::Entry gone;
			many.Pictures.Remove(Wstring(name), &gone);
			delete gone.Surface;
		}
		many.Pictures.KeepSize = false;
		Check("taken out: 40, still 256 buckets", many.Pictures.Count == 40 && many.Pictures.TableSize == 256);
		many.Load_Bitmap("P7.BMP", small.data(), 0, 2);
		Check("loaded again: halved", many.Pictures.Count == 40 && many.Pictures.TableSize == 128
			&& many.Pictures.Find(Wstring("p7.bmp")) != nullptr && many.Pictures.Find(Wstring("p39.bmp")) != nullptr);
	}

	if constexpr (Fixes::Enabled) {
		// FIX PcxBitmapNarrowSurface: mode 1 writes each index as a byte
		// along the pitch (the executable writes words past the surface).
		file = Bitmap(3, 2, Quads(), {1, 2, 3, 0, 4, 5, 6, 0});
		Check("FIX PcxBitmapNarrowSurface: true", pcx.Load_Bitmap("narrow.bmp", file.data(), 0, 1));
		entry = pcx.Pictures.Find(Wstring("narrow.bmp"));
		if (entry != nullptr) {
			auto const * const bytes = static_cast<unsigned char const *>(entry->Surface->Lock(0, 0));
			Check("FIX PcxBitmapNarrowSurface", bytes[0] == 4 && bytes[1] == 5 && bytes[2] == 6 && bytes[3] == 1
				&& bytes[4] == 2 && bytes[5] == 3);
			entry->Surface->Unlock();
		}

		// FIX PcxBitmapColourTable: biClrUsed 2: colours past it black
		// (the executable packs the block's uninitialized bytes).
		std::vector<unsigned char> two(quads.begin(), quads.begin() + 8);
		file = Bitmap(3, 1, two, {0, 1, 3, 0});
		Check("FIX PcxBitmapColourTable: true", pcx.Load_Bitmap("two.bmp", file.data(), 0, 2));
		entry = pcx.Pictures.Find(Wstring("two.bmp"));
		if (entry != nullptr) {
			Check("FIX PcxBitmapColourTable", Pixel16(entry->Surface, 0, 0) == Packed0
				&& Pixel16(entry->Surface, 1, 0) == Blue && Pixel16(entry->Surface, 2, 0) == 0);
		}

		// FIX PcxBitmapStride: a pixel past the copied bytes reads as 0.
		file = Bitmap(3, 2, Quads(), {1, 1, 1, 0});
		Check("FIX PcxBitmapStride short: true", pcx.Load_Bitmap("short.bmp", file.data(), 0, 2));
		entry = pcx.Pictures.Find(Wstring("short.bmp"));
		if (entry != nullptr) {
			Check("FIX PcxBitmapStride short", Pixel16(entry->Surface, 0, 0) == Packed0
				&& Pixel16(entry->Surface, 0, 1) == Blue);
		}
	}
}

// A surface whose lock fails (the executable's DSurface answers null when
// DirectDraw refuses).
class NoLock : public BSurface
{
public:
	NoLock() : BSurface(2, 2) {}
	void * Lock(int, int) override
	{
		++LockLevel;
		return nullptr;
	}
};

void FillSurface(BSurface & surface, unsigned short value)
{
	auto * const at = static_cast<unsigned short *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		at[i] = value;
	}
	surface.Unlock();
}

void TestTileToSurface()
{
	PCX pcx;
	// The source, 3 x 2: pixel (x, y) is 100 + 10 y + x.
	BSurface source(3, 2);
	{
		auto * const at = static_cast<unsigned short *>(source.Lock(0, 0));
		for (int y = 0; y < 2; ++y) {
			for (int x = 0; x < 3; ++x) {
				at[y * 3 + x] = static_cast<unsigned short>(100 + 10 * y + x);
			}
		}
		source.Unlock();
	}
	BSurface dest(6, 4);
	FillSurface(dest, 0xEEEE);

	// A 4 x 3 rectangle at (1, 1) from source column 2, row 1: the
	// rectangle is wider than the source ((3 - 4) / 2 = 0, toward zero)
	// and taller ((2 - 3) / 2 = 0): no offsets. Pixel (c, r) is the
	// source's ((2 + c) % 3, (1 + r) % 2).
	RectangleStruct rect{1, 1, 4, 3};
	Check("tile: true", pcx.TileToSurface(&rect, &dest, &source, 2, 1));
	bool tiled = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			unsigned short const expected = static_cast<unsigned short>(100 + 10 * ((1 + r) % 2) + (2 + c) % 3);
			tiled = tiled && Pixel16(&dest, 1 + c, 1 + r) == expected;
		}
	}
	Check("tile: the rectangle", tiled);
	Check("tile: (1, 1) is source (2, 1), (2, 1) source (0, 1)", Pixel16(&dest, 1, 1) == 112
		&& Pixel16(&dest, 2, 1) == 110);
	Check("tile: around it untouched", Pixel16(&dest, 0, 1) == 0xEEEE && Pixel16(&dest, 5, 1) == 0xEEEE
		&& Pixel16(&dest, 1, 0) == 0xEEEE);
	Check("tile: both unlocked", dest.LockLevel == 0 && source.LockLevel == 0);

	// A 1 x 1 rectangle on a 5 x 4 source: offsets (5 - 1) / 2 = 2 and
	// (4 - 1) / 2 = 1, so (x, y) = (0, 0) reads the source's (2, 1).
	BSurface big(5, 4);
	{
		auto * const at = static_cast<unsigned short *>(big.Lock(0, 0));
		for (int i = 0; i < 20; ++i) {
			at[i] = static_cast<unsigned short>(i);
		}
		big.Unlock();
	}
	FillSurface(dest, 0);
	RectangleStruct one{0, 0, 1, 1};
	Check("centred: true", pcx.TileToSurface(&one, &dest, &big, 0, 0));
	Check("centred: source (2, 1)", Pixel16(&dest, 0, 0) == 7 && Pixel16(&dest, 1, 0) == 0);
	// (4, 3) from there: (6 % 5, 4 % 4) = (1, 0).
	Check("centred, moved: true", pcx.TileToSurface(&one, &dest, &big, 4, 3));
	Check("centred, moved: source (1, 0)", Pixel16(&dest, 0, 0) == 1);

	// A lock that fails: false; the destination's own failing, the source
	// is not locked; the source's failing, the destination is unlocked.
	NoLock failing;
	Check("no dest lock: false", !pcx.TileToSurface(&one, &failing, &source, 0, 0));
	Check("no dest lock: source untouched", source.LockLevel == 0);
	Check("no source lock: false", !pcx.TileToSurface(&one, &dest, &failing, 0, 0));
	Check("no source lock: dest unlocked", dest.LockLevel == 0);

	if constexpr (Fixes::Enabled) {
		// FIX PcxTileBounds: a negative column wraps into the source (x -2
		// plus the offset (3 - 1) / 2 = 1 is column -1: 2), pixels outside
		// the destination are not written, and an empty source draws
		// nothing.
		FillSurface(dest, 0);
		Check("FIX PcxTileBounds: true", pcx.TileToSurface(&one, &dest, &source, -2, 0));
		Check("FIX PcxTileBounds: wrapped", Pixel16(&dest, 0, 0) == 102);
		RectangleStruct outside{5, 3, 3, 3};
		Check("FIX PcxTileBounds: clipped", pcx.TileToSurface(&outside, &dest, &source, 0, 0)
			&& Pixel16(&dest, 5, 3) == 100 && dest.LockLevel == 0);
		// An empty source that locks (a block of its own): the executable
		// divides by its width 0.
		unsigned short block[1] = {};
		BSurface empty(0, 0, 2, block);
		Check("FIX PcxTileBounds: empty source", pcx.TileToSurface(&one, &dest, &empty, 0, 0)
			&& Pixel16(&dest, 0, 0) == 102 && dest.LockLevel == 0 && empty.LockLevel == 0);
	}
}

} // namespace

int main()
{
	TestLoadBitmap();
	TestTileToSurface();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
