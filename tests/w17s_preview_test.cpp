// The map preview picture (wave 17a, shell pass).
// VERIFIES 0x640710
// VERIFIES 0x640A40
// VERIFIES 0x641B00
// VERIFIES 0x641DB0
// VERIFIES 0x642130
// VERIFIES 0x6425F0
// VERIFIES 0x7BA4D0
// VERIFIES 0x4AEC30
//
// Expected values by hand from the disassembly, in the display format
// 5:6:5 (red shifts 3 / 11, green 2 / 5, blue 3 / 0). The DirectDraw
// surfaces are the host fakes of tests/w13s_ddraw.h, made one per request;
// a copy between rectangles of different sizes takes the source pixel at
// (left + x * source width / dest width, top + y * source height / dest
// height), the fake's own rule (DirectDraw's stretch is the driver's). The
// LZO blocks of PreviewPack are written by hand as literal runs (first
// byte 17 + n, the n bytes, then the end marker 0x11 0 0). DrawMap's cell
// walk, usable-area test and pixel places are those of the converted
// MapClass and TacticalClass members (verified elsewhere); its corner,
// squares and marker places come from a Python model of the same
// arithmetic (re/briefs/w17s-tools/w17s_drawmap_model.py), checked by hand
// for the marker at 640.
#include "scenario/previewclass.h"

#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "file/ramfileclass.h"
#include "file/rawfileclass.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/dialogshims.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
#include <memory>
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

// ---- surfaces ------------------------------------------------------------------

struct StretchSurface : FakeDDSurface
{
	using FakeDDSurface::FakeDDSurface;

	int Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
		unsigned flags, Platform::DDBltFX * fx) override
	{
		if (source == nullptr || sourceRect == nullptr || destRect == nullptr) {
			return FakeDDSurface::Blt(destRect, source, sourceRect, flags, fx);
		}
		++Blts;
		auto * const from = static_cast<FakeDDSurface *>(source);
		int const dw = destRect->Right - destRect->Left;
		int const dh = destRect->Bottom - destRect->Top;
		int const sw = sourceRect->Right - sourceRect->Left;
		int const sh = sourceRect->Bottom - sourceRect->Top;
		for (int y = 0; y < dh; ++y) {
			for (int x = 0; x < dw; ++x) {
				Word(destRect->Left + x, destRect->Top + y)
					= from->Word(sourceRect->Left + x * sw / dw, sourceRect->Top + y * sh / dh);
			}
		}
		return Platform::DD_OK;
	}
};

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<StretchSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<StretchSurface>> Made;
};

MakingDirectDraw directDraw;

StretchSurface & Fake(DSurface * surface)
{
	return *static_cast<StretchSurface *>(surface->VideoSurfacePtr);
}

unsigned short Pack565(unsigned red, unsigned green, unsigned blue)
{
	return static_cast<unsigned short>(((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
}

// A 12-bit colour 0x0RGB as the display packs it (each 4 bits on top).
unsigned short Pack12(unsigned color)
{
	return Pack565(((color >> 8) & 0xF) << 4, ((color >> 4) & 0xF) << 4, (color & 0xF) << 4);
}

// The memory surface standing in for DSurface::Alternate (two bytes a
// pixel); it can refuse its lock and records the fill and the copy.
struct Alternate : BSurface
{
	Alternate(int width, int height)
		: BSurface(width, height, 2, nullptr)
	{
	}

	void * Lock(int x, int y) override
	{
		if (Refuse) {
			return nullptr;
		}
		++Locks;
		return BSurface::Lock(x, y);
	}

	bool Unlock() override
	{
		++Unlocks;
		return BSurface::Unlock();
	}

	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(rect);
		FillColor = color;
		return true;
	}

	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override
	{
		CopyTo.push_back(*toRect);
		CopyFrom.push_back(*fromRect);
		CopySource = source;
		CopyFlags = (transparent ? 1 : 0) | (unknown2 ? 2 : 0);
		return true;
	}

	bool Refuse = false;
	int Locks = 0;
	int Unlocks = 0;
	std::vector<RectangleStruct> Fills;
	unsigned FillColor = 0xFFFFFFFFu;
	std::vector<RectangleStruct> CopyTo;
	std::vector<RectangleStruct> CopyFrom;
	Surface * CopySource = nullptr;
	int CopyFlags = -1;
};

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// ---- PreviewPack -----------------------------------------------------------------

// One LZO block of `bytes` as literals: the straw's header (packed and
// unpacked counts), 17 + n, the bytes, the end marker.
void Block(std::vector<unsigned char> & out, std::vector<unsigned char> const & bytes)
{
	unsigned const n = static_cast<unsigned>(bytes.size());
	unsigned const packed = n + 4;
	out.push_back(static_cast<unsigned char>(packed & 0xFF));
	out.push_back(static_cast<unsigned char>(packed >> 8));
	out.push_back(static_cast<unsigned char>(n & 0xFF));
	out.push_back(static_cast<unsigned char>(n >> 8));
	out.push_back(static_cast<unsigned char>(17 + n));
	out.insert(out.end(), bytes.begin(), bytes.end());
	out.push_back(0x11);
	out.push_back(0);
	out.push_back(0);
}

std::string Base64(std::vector<unsigned char> const & bytes)
{
	static char const alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	for (std::size_t i = 0; i < bytes.size(); i += 3) {
		unsigned const a = bytes[i];
		unsigned const b = i + 1 < bytes.size() ? bytes[i + 1] : 0u;
		unsigned const c = i + 2 < bytes.size() ? bytes[i + 2] : 0u;
		unsigned const word = (a << 16) | (b << 8) | c;
		out += alphabet[(word >> 18) & 63];
		out += alphabet[(word >> 12) & 63];
		out += i + 1 < bytes.size() ? alphabet[(word >> 6) & 63] : '=';
		out += i + 2 < bytes.size() ? alphabet[word & 63] : '=';
	}
	return out;
}

// The [PreviewPack] section: the text in lines of 40.
std::string PackSection(std::vector<unsigned char> const & stream)
{
	std::string const text = Base64(stream);
	std::string out = "[PreviewPack]\n";
	int key = 1;
	for (std::size_t i = 0; i < text.size(); i += 40, ++key) {
		out += std::to_string(key) + "=" + text.substr(i, 40) + "\n";
	}
	return out;
}

void Load(INIClass & ini, std::string text)
{
	text += "\n";
	RAMFileClass file(&text[0], static_cast<int>(text.size()));
	ini.Load(file, false);
}

// Six pixels, red, green and blue each.
std::vector<unsigned char> const rgb = {
	0xF8, 0x00, 0x00, 0x00, 0xFC, 0x00, 0x00, 0x00, 0xF8,
	0x10, 0x24, 0x38, 0x80, 0x81, 0x82, 0xFF, 0xFF, 0xFF,
};

std::vector<unsigned char> Slice(std::size_t from, std::size_t count)
{
	return std::vector<unsigned char>(rgb.begin() + static_cast<long>(from), rgb.begin() + static_cast<long>(from + count));
}

unsigned short Expected(int pixel)
{
	return Pack565(rgb[pixel * 3], rgb[pixel * 3 + 1], rgb[pixel * 3 + 2]);
}

void Test_ReadPreviewPack()
{
	Alternate alternate(64, 64);
	DSurface::Alternate = &alternate;

	// Two blocks of three pixels: a picture of 3 x 2; the old one deleted.
	{
		std::vector<unsigned char> stream;
		Block(stream, Slice(0, 9));
		Block(stream, Slice(9, 9));
		INIClass ini;
		Load(ini, "[Preview]\nSize=0,0,3,2\n" + PackSection(stream));
		PreviewClass preview;
		preview.ImageSurface = new DSurface(2, 2, true, false);
		StretchSurface & old = Fake(preview.ImageSurface);
		Check("pack: true", preview.ReadPreviewPack(ini));
		Check("pack: the old picture gone", old.Releases == 1);
		bool sized = preview.ImageSurface != nullptr && preview.ImageSurface->Width == 3
			&& preview.ImageSurface->Height == 2;
		Check("pack: 3 x 2", sized);
		if (sized) {
			StretchSurface & made = Fake(preview.ImageSurface);
			bool pixels = true;
			for (int i = 0; i < 6; ++i) {
				pixels = pixels && made.Word(i % 3, i / 3) == Expected(i);
			}
			Check("pack: the pixels", pixels);
			Check("pack: the picture unlocked", preview.ImageSurface->LockLevel == 0);
		}
		Check("pack: the Alternate locked twice and unlocked twice", alternate.Locks == 2 && alternate.Unlocks == 2
			&& alternate.LockLevel == 0);
		Check("pack: the packed bytes read into the Alternate",
			std::memcmp(alternate.Buffer.Block, stream.data(), stream.size()) == 0);
	}

	// Five pixels for six: false, the five drawn, the last left 0.
	{
		std::vector<unsigned char> stream;
		Block(stream, Slice(0, 9));
		Block(stream, Slice(9, 6));
		INIClass ini;
		Load(ini, "[Preview]\nSize=0,0,3,2\n" + PackSection(stream));
		PreviewClass preview;
		alternate.Locks = alternate.Unlocks = 0;
		Check("short: false", !preview.ReadPreviewPack(ini));
		if (preview.ImageSurface != nullptr) {
			StretchSurface & made = Fake(preview.ImageSurface);
			bool pixels = true;
			for (int i = 0; i < 5; ++i) {
				pixels = pixels && made.Word(i % 3, i / 3) == Expected(i);
			}
			Check("short: five pixels, the sixth 0", pixels && made.Word(2, 1) == 0);
			Check("short: the picture unlocked", preview.ImageSurface->LockLevel == 0);
		}
		Check("short: the Alternate unlocked twice", alternate.Locks == 2 && alternate.Unlocks == 2);
	}

	// No block: true, the picture blank; the Alternate locked once.
	{
		INIClass ini;
		Load(ini, "[Preview]\nSize=4,4,2,1\n");
		PreviewClass preview;
		alternate.Locks = alternate.Unlocks = 0;
		Check("no block: true", preview.ReadPreviewPack(ini));
		Check("no block: 2 x 1 of 0", preview.ImageSurface != nullptr && preview.ImageSurface->Width == 2
			&& preview.ImageSurface->Height == 1 && Fake(preview.ImageSurface).Word(0, 0) == 0
			&& Fake(preview.ImageSurface).Word(1, 0) == 0);
		Check("no block: one lock", alternate.Locks == 1 && alternate.Unlocks == 1);
	}

	// The size: a short entry takes the rest from the map's VisibleRect, a
	// missing one is 0 by 0.
	{
		MapClass::Instance.VisibleRect = RectangleStruct{1, 2, 4, 3};
		INIClass ini;
		Load(ini, "[Preview]\nSize=9,9,5\n");
		PreviewClass preview;
		preview.ReadPreviewPack(ini);
		Check("size: short", preview.ImageSurface != nullptr && preview.ImageSurface->Width == 5
			&& preview.ImageSurface->Height == 3);
		INIClass none;
		Load(none, "[Other]\nA=1\n");
		PreviewClass empty;
		empty.ReadPreviewPack(none);
		Check("size: missing", empty.ImageSurface != nullptr && empty.ImageSurface->Width == 0
			&& empty.ImageSurface->Height == 0);
		MapClass::Instance.VisibleRect = RectangleStruct{};
	}

	// The Alternate gives no pixels: true at once, nothing unlocked.
	{
		std::vector<unsigned char> stream;
		Block(stream, Slice(0, 9));
		INIClass ini;
		Load(ini, "[Preview]\nSize=0,0,3,1\n" + PackSection(stream));
		PreviewClass preview;
		alternate.Refuse = true;
		alternate.Locks = alternate.Unlocks = 0;
		Check("refused: true", preview.ReadPreviewPack(ini));
		Check("refused: no unlock, the picture blank", alternate.Unlocks == 0 && preview.ImageSurface != nullptr
			&& Fake(preview.ImageSurface).Word(0, 0) == 0);
		alternate.Refuse = false;
	}
	DSurface::Alternate = nullptr;
}

// ---- PCX -------------------------------------------------------------------------

void WriteFile(char const * name, std::vector<unsigned char> const & bytes)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

// A 24-bit PCX of 2 x 2 (three planes, each line's bytes literal; a byte of
// 0xC0 or more as a run of one).
std::vector<unsigned char> Pcx(unsigned char maker)
{
	std::vector<unsigned char> out(128, 0);
	out[0] = maker;
	out[1] = maker == 10 ? 5 : 0;
	out[2] = 1;
	out[3] = maker == 10 ? 8 : 0;
	out[8] = 1;  // XMax
	out[10] = 1; // YMax
	out[0x41] = 3;
	out[0x42] = 2; // bytes a line
	unsigned char const lines[2][6] = {
		{0xF8, 0x00, 0x00, 0xFC, 0x00, 0x08},
		{0x10, 0xC8, 0x20, 0x30, 0x40, 0xF8},
	};
	for (auto const & line : lines) {
		for (unsigned char byte : line) {
			if (byte >= 0xC0) {
				out.push_back(0xC1);
			}
			out.push_back(byte);
		}
	}
	return out;
}

void Test_ReadPCXPreview()
{
	char const * const name = "W17SPREV.PCX";
	RemoveFile(name);

	// No file: false, the old picture kept.
	PreviewClass preview;
	preview.ImageSurface = new DSurface(2, 2, true, false);
	DSurface * const old = preview.ImageSurface;
	Check("pcx: no file", !preview.ReadPCXPreview(name) && preview.ImageSurface == old && Fake(old).Releases == 0);

	// A picture: true, the old one gone, the pixels copied.
	WriteFile(name, Pcx(10));
	StretchSurface & oldFake = Fake(old);
	Check("pcx: read", preview.ReadPCXPreview(name));
	Check("pcx: the old picture gone", oldFake.Releases == 1);
	bool const sized = preview.ImageSurface != nullptr && preview.ImageSurface->Width == 2
		&& preview.ImageSurface->Height == 2;
	Check("pcx: 2 x 2", sized);
	if (sized) {
		StretchSurface & made = Fake(preview.ImageSurface);
		Check("pcx: the pixels", made.Word(0, 0) == Pack565(0xF8, 0x00, 0x00) && made.Word(1, 0) == Pack565(0x00, 0xFC, 0x08)
			&& made.Word(0, 1) == Pack565(0x10, 0x20, 0x40) && made.Word(1, 1) == Pack565(0xC8, 0x30, 0xF8));
	}

	// A file that is no PCX: false, the picture deleted.
	WriteFile(name, Pcx(0));
	StretchSurface & before = Fake(preview.ImageSurface);
	Check("pcx: not a pcx", !preview.ReadPCXPreview(name) && preview.ImageSurface == nullptr && before.Releases == 1);
	RemoveFile(name);
}

// ---- the paletted form -----------------------------------------------------------

DSurface * Picture(int width, int height, std::vector<unsigned short> const & pixels)
{
	DSurface * const surface = new DSurface(width, height, true, false);
	StretchSurface & fake = Fake(surface);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			fake.Word(x, y) = pixels[static_cast<std::size_t>(y * width + x)];
		}
	}
	return surface;
}

// A colour 0x0RGB with low bits that the cut to 4 bits drops.
unsigned short Rough(unsigned color)
{
	return Pack565((((color >> 8) & 0xF) << 4) | 8, (((color >> 4) & 0xF) << 4) | 0xC, ((color & 0xF) << 4) | 8);
}

// Palette entries at or past `known` are not compared (the executable
// leaves them as the heap had them, see FIX PreviewPaletteUnset).
bool Has(void * data, int bytes, std::vector<int> const & head, std::vector<unsigned short> const & palette,
	std::vector<unsigned char> const & indices, std::size_t known = static_cast<std::size_t>(-1))
{
	auto const * block = static_cast<unsigned char const *>(data);
	std::size_t const size = 12 + palette.size() * 2 + indices.size();
	if (data == nullptr || bytes != static_cast<int>(size)) {
		std::printf("  bytes %d, %zu expected\n", bytes, size);
		return false;
	}
	int sizes[3];
	std::memcpy(sizes, block, 12);
	if (sizes[0] != head[0] || sizes[1] != head[1] || sizes[2] != head[2]) {
		std::printf("  head %d %d %d\n", sizes[0], sizes[1], sizes[2]);
		return false;
	}
	for (std::size_t i = 0; i < palette.size(); ++i) {
		unsigned short entry;
		std::memcpy(&entry, block + 12 + i * 2, 2);
		if (i < known && entry != palette[i]) {
			std::printf("  colour %zu: %#x\n", i, entry);
			return false;
		}
	}
	for (std::size_t i = 0; i < indices.size(); ++i) {
		if (block[12 + palette.size() * 2 + i] != indices[i]) {
			std::printf("  pixel %zu: %d\n", i, block[12 + palette.size() * 2 + i]);
			return false;
		}
	}
	return true;
}

void Test_CreatePalettedPreview()
{
	PreviewClass preview;
	int bytes = -7;
	Check("paletted: no picture", preview.CreatePalettedPreview(4, bytes) == nullptr && bytes == -7);

	// 9 x 3 halves to 4 x 1: A, A, B, C (the fake's stretch takes the full
	// picture's columns 0, 2, 4 and 6 of row 0).
	unsigned const A = 0xF00, B = 0x080, C = 0x090;
	unsigned const row[9] = {A, A, A, A, B, B, C, C, 0x555};
	std::vector<unsigned short> pixels;
	for (int y = 0; y < 3; ++y) {
		for (unsigned color : row) {
			pixels.push_back(Rough(y == 2 ? 0x555 : color));
		}
	}
	preview.ImageSurface = Picture(9, 3, pixels);
	std::vector<unsigned short> const before(Fake(preview.ImageSurface).Memory.begin(), Fake(preview.ImageSurface).Memory.end());

	// Two colours: A (twice), then B before C (a tie of one each, the lower
	// colour first); C is nearest B (16 against 384).
	void * data = preview.CreatePalettedPreview(2, bytes);
	Check("paletted: two colours", Has(data, bytes, {4, 1, 2}, {0xF00, 0x080}, {0, 0, 1, 1}));
	::operator delete(data);
	// Four colours: A, B, C and an unused 0 (in the fixed build; the
	// executable leaves the fourth as the heap had it).
	data = preview.CreatePalettedPreview(4, bytes);
	Check("paletted: four colours", Has(data, bytes, {4, 1, 4}, {0xF00, 0x080, 0x090, 0}, {0, 0, 1, 2},
		Fixes::Enabled ? 4 : 3));
	::operator delete(data);
	// None: every pixel 0.
	data = preview.CreatePalettedPreview(0, bytes);
	Check("paletted: no colours", Has(data, bytes, {4, 1, 0}, {}, {0, 0, 0, 0}));
	::operator delete(data);
	Check("paletted: the picture untouched", std::vector<unsigned short>(Fake(preview.ImageSurface).Memory.begin(),
		Fake(preview.ImageSurface).Memory.end()) == before);

	// 272 colours (34 x 32 halves to 17 x 16), all once: in order of their
	// 12-bit value; a pixel's index its colour's place, 0 from 256 on; the
	// last 28 of the 300 entries 0 (in the fixed build: FIX
	// PreviewPaletteUnset).
	std::vector<unsigned short> big;
	auto colorOf = [](int k) { return static_cast<unsigned>((271 - k) * 13 + 5); };
	for (int y = 0; y < 32; ++y) {
		for (int x = 0; x < 34; ++x) {
			big.push_back(Rough(colorOf((y / 2) * 17 + x / 2)));
		}
	}
	delete preview.ImageSurface;
	preview.ImageSurface = Picture(34, 32, big);
	std::vector<unsigned short> palette(300, 0);
	for (int place = 0; place < 272; ++place) {
		palette[static_cast<std::size_t>(place)] = static_cast<unsigned short>(colorOf(271 - place));
	}
	std::vector<unsigned char> indices;
	for (int k = 0; k < 272; ++k) {
		int const place = 271 - k;
		indices.push_back(static_cast<unsigned char>(place < 256 ? place : 0));
	}
	data = preview.CreatePalettedPreview(300, bytes);
	Check("paletted: 272 colours", Has(data, bytes, {17, 16, 300}, palette, indices, Fixes::Enabled ? 300 : 272));
	::operator delete(data);
}

void Test_CreatePreviewSurface()
{
	// 3 x 2 of three colours; the index 5 is past them: colour 0 in the
	// fixed build (FIX PreviewSurfaceIndexBound), the executable reads the
	// bytes after the colours (the pixels 5 and 0: colour 0x0005).
	unsigned char block[12 + 6 + 6];
	int const sizes[3] = {3, 2, 3};
	std::memcpy(block, sizes, 12);
	unsigned short const colors[3] = {0x0F00, 0x00F0, 0x0ABC};
	std::memcpy(block + 12, colors, 6);
	unsigned char const pixels[6] = {0, 1, 2, 2, 5, 0};
	std::memcpy(block + 18, pixels, 6);

	PreviewClass preview;
	preview.ImageSurface = new DSurface(1, 1, true, false);
	StretchSurface & old = Fake(preview.ImageSurface);
	preview.CreatePreviewSurface(block);
	Check("surface: the old picture gone", old.Releases == 1);
	bool const sized = preview.ImageSurface != nullptr && preview.ImageSurface->Width == 3
		&& preview.ImageSurface->Height == 2;
	Check("surface: 3 x 2", sized);
	if (sized) {
		StretchSurface & made = Fake(preview.ImageSurface);
		Check("surface: the colours widened", made.Word(0, 0) == Pack12(0x0F00) && made.Word(1, 0) == Pack12(0x00F0)
			&& made.Word(2, 0) == Pack12(0x0ABC) && made.Word(0, 1) == Pack12(0x0ABC) && made.Word(1, 1) == (Fixes::Enabled ? 0 : Pack12(0x0005))
			&& made.Word(2, 1) == Pack12(0x0F00));
		Check("surface: 0x0ABC by hand", Pack12(0x0ABC) == ((0xA0 >> 3) << 11 | (0xB0 >> 2) << 5 | (0xC0 >> 3)));
	}

	// A round trip: the paletted form of a picture made from a block is
	// that block again (its pixels already of 4 bits a channel).
	PreviewClass twice;
	std::vector<unsigned short> full;
	unsigned const grid[2][3] = {{0x123, 0x456, 0x123}, {0x789, 0x123, 0xFED}};
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 6; ++x) {
			full.push_back(Pack12(grid[y / 2][x / 2]));
		}
	}
	twice.ImageSurface = Picture(6, 4, full);
	int bytes = 0;
	void * const data = twice.CreatePalettedPreview(4, bytes);
	twice.CreatePreviewSurface(data);
	::operator delete(data);
	bool same = twice.ImageSurface != nullptr && twice.ImageSurface->Width == 3 && twice.ImageSurface->Height == 2;
	if (same) {
		for (int y = 0; y < 2; ++y) {
			for (int x = 0; x < 3; ++x) {
				same = same && Fake(twice.ImageSurface).Word(x, y) == Pack12(grid[y][x]);
			}
		}
	}
	Check("surface: round trip", same);
}

// ---- the start points ------------------------------------------------------------

std::vector<void *> validated;
LTRBStruct controlRect{};
bool hasRect = true;
char dialogHandle;
char controlHandle;

void Test_DrawStartPoints()
{
	Platform::ValidateRectHandler = [](void * window, void const * rect) {
		validated.push_back(window);
		return rect == nullptr ? 1 : 0;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == &dialogHandle && id == 0x468 ? &controlHandle : nullptr;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window != &controlHandle || !hasRect) {
			return 0;
		}
		*rect = controlRect;
		return 1;
	};
	// The game window's client area at the origin (UI::GetDisplayRect asks
	// it; without an answer the executable takes its stack's words, see
	// FIX UIDisplayRectOrigin).
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 640, 480};
		return 1;
	};
	Alternate alternate(8, 8);
	DSurface::Alternate = &alternate;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;

	// No picture: the update region validated, nothing drawn.
	PreviewClass preview;
	preview.DrawStartPoints(&dialogHandle);
	Check("start: validated without a picture", validated.size() == 1 && validated[0] == &dialogHandle
		&& alternate.Fills.empty() && alternate.CopyTo.empty());

	struct Case
	{
		char const * What;
		int PictureWidth, PictureHeight;
		LTRBStruct Rect;
		RectangleStruct To;
	};
	// By hand: scale = the smaller of height * 1000 / picture height and
	// width * 1000 / picture width; the copy is the picture times scale /
	// 1000, centred (half the area less half the copy, each truncated).
	Case const cases[] = {
		// 4000 and 3000: 300 x 150 at (10, 20 + 100 - 75).
		{"wide", 100, 50, {10, 20, 310, 220}, {10, 45, 300, 150}},
		// 4714 and 3366: 100980 / 1000 = 100, 23562 / 1000 = 23; 50 - 50,
		// 16 - 11.
		{"truncated", 30, 7, {0, 0, 101, 33}, {0, 5, 100, 23}},
		// 2500 and 10000: 25 x 100 at (5 + 50 - 12, 7 + 0).
		{"tall", 10, 40, {5, 7, 105, 107}, {43, 7, 25, 100}},
	};
	for (Case const & one : cases) {
		delete preview.ImageSurface;
		preview.ImageSurface = new DSurface(one.PictureWidth, one.PictureHeight, true, false);
		controlRect = one.Rect;
		alternate.Fills.clear();
		alternate.CopyTo.clear();
		alternate.CopyFrom.clear();
		preview.DrawStartPoints(&dialogHandle);
		char what[96];
		std::snprintf(what, sizeof what, "start %s: the control's area filled with 0", one.What);
		Check(what, alternate.Fills.size() == 1 && Same(alternate.Fills[0], one.Rect.Left, one.Rect.Top,
			one.Rect.Right - one.Rect.Left, one.Rect.Bottom - one.Rect.Top) && alternate.FillColor == 0);
		std::snprintf(what, sizeof what, "start %s: the picture copied", one.What);
		Check(what, alternate.CopyTo.size() == 1 && Same(alternate.CopyTo[0], one.To.X, one.To.Y, one.To.Width,
			one.To.Height) && Same(alternate.CopyFrom[0], 0, 0, one.PictureWidth, one.PictureHeight)
			&& alternate.CopySource == preview.ImageSurface && alternate.CopyFlags == 0);
	}

	// No control rectangle: a zero area and a zero copy (FIX
	// PreviewStartsRectUnset: the executable takes the stack's garbage).
	if constexpr (Fixes::Enabled) {
		hasRect = false;
		alternate.Fills.clear();
		alternate.CopyTo.clear();
		preview.DrawStartPoints(&dialogHandle);
		Check("start: no rectangle", alternate.Fills.size() == 1 && Same(alternate.Fills[0], 0, 0, 0, 0)
			&& alternate.CopyTo.size() == 1 && Same(alternate.CopyTo[0], 0, 0, 0, 0));
		hasRect = true;
	}

	// Start points without STARTBUT.SHP and without a font: nothing more is
	// drawn (the count of 1 to 8 and the map's size read).
	scenario.Width = 50;
	scenario.Height = 40;
	scenario.NumberStartingPoints = 3;
	scenario.StartingPoints[0] = Point2D{10, 10};
	if constexpr (Fixes::Enabled) {
		// FIX PreviewStartsNoYellow: without a "Yellow" scheme the
		// executable prints the number through null; the fixed build's.
		alternate.Fills.clear();
		alternate.CopyTo.clear();
		preview.DrawStartPoints(&dialogHandle);
		Check("start: points without a shape or font", alternate.Fills.size() == 1 && alternate.CopyTo.size() == 1);
	}
	scenario.NumberStartingPoints = 9;
	alternate.Fills.clear();
	preview.DrawStartPoints(&dialogHandle);
	Check("start: nine points", alternate.Fills.size() == 1);

	// An empty picture: validated, nothing drawn (FIX
	// PreviewStartsEmptyPicture: the executable divides by zero).
	if constexpr (Fixes::Enabled) {
		delete preview.ImageSurface;
		preview.ImageSurface = new DSurface(0, 5, true, false);
		alternate.Fills.clear();
		std::size_t const asked = validated.size();
		preview.DrawStartPoints(&dialogHandle);
		Check("start: an empty picture", validated.size() == asked + 1 && alternate.Fills.empty());
	}

	ScenarioClass::Instance = nullptr;
	DSurface::Alternate = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
}

// ---- the map -------------------------------------------------------------------

// A blitter that keeps where each run went.
struct MarkRecorder final : Blitter
{
	void Blit_Copy(void * dst, unsigned char *, int, int, unsigned short *, unsigned short *, int, int) override
	{
		Runs.push_back(dst);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char *, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override
	{
		Runs.push_back(dst);
	}
	void Blit_Move(void * dst, unsigned char *, int, int, unsigned short *, unsigned short *, int) override
	{
		Runs.push_back(dst);
	}
	void Blit_Move_Tinted(void * dst, unsigned char *, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
		Runs.push_back(dst);
	}
	std::vector<void *> Runs;
};

// mmpb.shp: one frame of 1 by 1 at (0, 0), its pixel at +0x20.
void WriteMarker()
{
	unsigned char bytes[0x24] = {};
	auto * const shape = reinterpret_cast<SHPStruct *>(bytes);
	shape->Type = 0;
	shape->Width = 1;
	shape->Height = 1;
	shape->Frames = 1;
	auto * const frame = reinterpret_cast<SHPFrame *>(bytes + 8);
	frame->Width = 1;
	frame->Height = 1;
	frame->Offset = 0x20;
	bytes[0x20] = 5;
	std::FILE * const out = std::fopen("mmpb.shp", "wb");
	Check("map: marker written", out != nullptr && std::fwrite(bytes, 1, sizeof bytes, out) == sizeof bytes);
	if (out != nullptr) {
		std::fclose(out);
	}
}

unsigned short MapPixel(int x, int y)
{
	return static_cast<unsigned short>(0x1000 + y * 32 + x);
}

bool InSquare(int x, int y, int left, int top)
{
	return x >= left && x < left + 4 && y >= top && y < top + 4;
}

void Test_DrawMap()
{
	MapClass & map = MapClass::Instance;
	CellClass ** const savedItems = map.Cells.Items;
	int const savedCapacity = map.Cells.Capacity;
	RectangleStruct const savedMapRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;

	// Cells 0..15 by 0..15; the walk (width 4) visits 84 of them, 50 of
	// them usable with the visible rectangle (1, 2, 30, 30): the corner is
	// column 255, row 5 (all 84 would give 254, 3).
	static std::vector<CellClass> storage(256);
	std::vector<CellClass *> pointers(0x40000, nullptr);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass & cell = storage[static_cast<std::size_t>(y * 16 + x)];
			cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			pointers[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		}
	}
	map.Cells.Items = pointers.data();
	map.Cells.Capacity = static_cast<int>(pointers.size());
	map.MapRect = RectangleStruct{0, 0, 4, 11};
	map.VisibleRect = RectangleStruct{1, 2, 30, 30};
	static TacticalClass tactical;
	TacticalClass::Instance = &tactical;

	// Waypoints 0 (9, 7) and 1 (12, 6) defined, 2 not, 3 (10, 10) defined:
	// three defined among the first eight, so 0 to 2 are walked and 3 is
	// left out. Column, row: 257, 8 and 259, 9: squares at (3, 2) and
	// (7, 3).
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	for (CellStruct & waypoint : scenario.Waypoints) {
		waypoint = CellStruct{0, 0};
	}
	scenario.Waypoints[0] = CellStruct{9, 7};
	scenario.Waypoints[1] = CellStruct{12, 6};
	scenario.Waypoints[3] = CellStruct{10, 10};
	scenario.Width = 50;
	scenario.Height = 40;
	for (int & index : scenario.HouseIndices) {
		index = -1;
	}
	// Start 0 is house 0 (scheme 1, with a convert); start 1 house 1
	// (scheme 0, none); start 3 would be house 0 again.
	scenario.HouseIndices[0] = 0;
	scenario.HouseIndices[1] = 1;
	scenario.HouseIndices[3] = 0;
	static HouseClass red;
	static HouseClass blue;
	red.ColorSchemeIndex = 1;
	blue.ColorSchemeIndex = 0;
	HouseClass * houses[2] = {&red, &blue};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	// Schemes 0 and 1 (each lists itself).
	Check("map: no schemes before", ColorScheme::Array.Count == 0);
	ColorScheme * const plain = new ColorScheme;
	ColorScheme * const colored = new ColorScheme;
	Check("map: the schemes", ColorScheme::Array.Count == 2 && ColorScheme::Array.Items[0] == plain
		&& ColorScheme::Array.Items[1] == colored);
	BytePalette palette{};
	BSurface screen(1, 1, 2, nullptr);
	auto * const light = new LightConvertClass(&palette, &palette, &screen, 1000, 1000, 1000, true, nullptr, 1);
	MarkRecorder recorder;
	for (Blitter *& entry : light->Blitters) {
		entry = &recorder;
	}
	colored->LightConvert = light;

	std::vector<unsigned short> pixels;
	for (int y = 0; y < 10; ++y) {
		for (int x = 0; x < 20; ++x) {
			pixels.push_back(MapPixel(x, y));
		}
	}
	DSurface target(1024, 768, true, false);
	StretchSurface & screenFake = Fake(&target);

	// No picture: nothing.
	PreviewClass preview;
	screenFake.FillWords(0xFFFF);
	std::size_t made = directDraw.Made.size();
	preview.DrawMap(target);
	Check("map: no picture", directDraw.Made.size() == made && screenFake.Word(385, 270) == 0xFFFF);

	// Without the marker file: no marker (asked first: once read, a loose
	// file is kept by the mix cache).
	preview.ImageSurface = Picture(20, 10, pixels);
	Drawing::RenderWidth = 640;
	preview.DrawMap(target);
	Check("map: no marker file", recorder.Runs.empty() && screenFake.Word(385, 270) == 0);

	WriteMarker();
	struct Case
	{
		int Width;
		RectangleStruct Target;
		RectangleStruct Inner;
		Point2D Marker;
	};
	// By hand (a 20 by 10 picture): 640: scale 10000 (20000, 10000),
	// 200 x 100 at (0, 50); 800: 10800, 216 x 108 at (0, 29); 1024: 15000,
	// 300 x 150 at (0, 55). The marker: 2 columns and 3 rows from the
	// corner over 50 and 40 (40000 and 75000 millionths) times the copy's
	// size, less 3 and 2, from its corner.
	Case const cases[] = {
		{640, {385, 270, 200, 200}, {0, 50, 200, 100}, {5, 55}},
		{800, {499, 379, 216, 166}, {0, 29, 216, 108}, {5, 35}},
		{1024, {570, 424, 300, 260}, {0, 55, 300, 150}, {9, 64}},
	};
	for (Case const & one : cases) {
		char what[96];
		Drawing::RenderWidth = one.Width;
		screenFake.FillWords(0xFFFF);
		recorder.Runs.clear();
		made = directDraw.Made.size();
		preview.DrawMap(target);

		// The squares on the picture.
		bool squares = true;
		for (int y = 0; y < 10; ++y) {
			for (int x = 0; x < 20; ++x) {
				unsigned short const expected = InSquare(x, y, 3, 2) || InSquare(x, y, 7, 3) ? 0 : MapPixel(x, y);
				squares = squares && Fake(preview.ImageSurface).Word(x, y) == expected;
			}
		}
		std::snprintf(what, sizeof what, "map %d: the squares", one.Width);
		Check(what, squares);

		// The work surface: one made, released; the marker once, at its
		// place.
		std::snprintf(what, sizeof what, "map %d: one work surface", one.Width);
		Check(what, directDraw.Made.size() == made + 1);
		if (directDraw.Made.size() == made + 1) {
			StretchSurface & work = *directDraw.Made.back();
			std::snprintf(what, sizeof what, "map %d: the work surface", one.Width);
			Check(what, work.Width == one.Target.Width && work.Height == one.Target.Height && work.Releases > 0);
			unsigned char * const at = work.Memory.data() + one.Marker.Y * work.Pitch + one.Marker.X * 2;
			std::snprintf(what, sizeof what, "map %d: the marker", one.Width);
			Check(what, recorder.Runs.size() == 1 && recorder.Runs[0] == at);
		}

		// The target: the copy of the picture (with its squares) in the
		// middle, 0 around it, the rest of the screen untouched.
		bool copied = true;
		for (int y = 0; y < one.Target.Height; ++y) {
			for (int x = 0; x < one.Target.Width; ++x) {
				unsigned short expected = 0;
				int const ix = x - one.Inner.X;
				int const iy = y - one.Inner.Y;
				if (ix >= 0 && ix < one.Inner.Width && iy >= 0 && iy < one.Inner.Height) {
					int const px = ix * 20 / one.Inner.Width;
					int const py = iy * 10 / one.Inner.Height;
					expected = InSquare(px, py, 3, 2) || InSquare(px, py, 7, 3) ? 0 : MapPixel(px, py);
				}
				copied = copied && screenFake.Word(one.Target.X + x, one.Target.Y + y) == expected;
			}
		}
		std::snprintf(what, sizeof what, "map %d: the target", one.Width);
		Check(what, copied);
		std::snprintf(what, sizeof what, "map %d: around the target", one.Width);
		Check(what, screenFake.Word(one.Target.X - 1, one.Target.Y) == 0xFFFF
			&& screenFake.Word(one.Target.X, one.Target.Y - 1) == 0xFFFF
			&& screenFake.Word(one.Target.X + one.Target.Width, one.Target.Y + one.Target.Height - 1) == 0xFFFF
			&& screenFake.Word(one.Target.X, one.Target.Y + one.Target.Height) == 0xFFFF);
	}

	// A map of no width: no marker, the rest as before (FIX
	// PreviewMapEmptyMap: the executable divides by zero).
	Drawing::RenderWidth = 640;
	if constexpr (Fixes::Enabled) {
		scenario.Width = 0;
		recorder.Runs.clear();
		screenFake.FillWords(0xFFFF);
		preview.DrawMap(target);
		Check("map: no width, no marker", recorder.Runs.empty() && screenFake.Word(385, 270) == 0);
		scenario.Width = 50;
	}

	// Start 0 without a house: no marker either.
	scenario.HouseIndices[0] = -1;
	recorder.Runs.clear();
	preview.DrawMap(target);
	Check("map: no house", recorder.Runs.empty());
	scenario.HouseIndices[0] = 0;
	preview.DrawMap(target);
	Check("map: the house again", recorder.Runs.size() == 1);

	// An empty picture: the squares (none fit), nothing more (FIX
	// PreviewMapEmptyPicture: the executable divides by zero).
	if constexpr (Fixes::Enabled) {
		delete preview.ImageSurface;
		preview.ImageSurface = new DSurface(0, 10, true, false);
		recorder.Runs.clear();
		screenFake.FillWords(0xFFFF);
		made = directDraw.Made.size();
		preview.DrawMap(target);
		Check("map: an empty picture", directDraw.Made.size() == made && recorder.Runs.empty()
			&& screenFake.Word(385, 270) == 0xFFFF);
	}
	std::remove("mmpb.shp");

	for (Blitter *& entry : light->Blitters) {
		entry = nullptr;
	}
	colored->LightConvert = nullptr;
	delete light;
	delete colored;
	delete plain;
	Drawing::RenderWidth = 0;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	ScenarioClass::Instance = nullptr;
	TacticalClass::Instance = nullptr;
	map.Cells.Items = savedItems;
	map.Cells.Capacity = savedCapacity;
	map.MapRect = savedMapRect;
	map.VisibleRect = savedVisible;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	Test_ReadPreviewPack();
	Test_ReadPCXPreview();
	Test_CreatePalettedPreview();
	Test_CreatePreviewSurface();
	Test_DrawStartPoints();
	Test_DrawMap();

	DSurface::WindowedMode = false;
	Platform::DirectDraw = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
