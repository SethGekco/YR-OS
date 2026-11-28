// A tile cell's picture, IsometricTileTypeClass::DrawCell (wave 19b, lower
// range), drawn for real on a 100 x 60 surface of words, through a light
// with 256 shade rows whose colours are their own index (so a pixel is the
// alpha table's word or'd with the picture's byte), with alpha and depth
// buffers of the view's size (100 x 60 words, rings that start at the
// first word unless a case moves them).
//
// Expected values from a small Python model written from the behaviour
// the header describes (diamond rows of width 60 - 4 |14 - r| centred in
// 60 columns, the clip as an intersection, the depth test, the fills, the
// checker board's parity quirk, the extra picture, the rings as modular
// indexes); the spot pixels by hand: intensity 1000 is alpha row 127, and
// the alpha table of 256 shades at row 127 and alpha 0x7F is 0x7F00
// (0x3F gives 0x3F00). The sums are the count of words that changed and
// the sum of index * 31 + value over them. The cell's picture bytes are 1
// + (7 i mod 250), its depth bytes 13 i mod 40; its extra picture is 6 x 4
// at (27, -3) from the cell's corner, bytes 0 where j mod 5 is 0 and 100 +
// j elsewhere, depth bytes j.
// VERIFIES 0x547CF0
#include "fakes.h"

#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/alphalightingremapclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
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

// A surface of words that notes its locks.
class Pixels : public Surface
{
public:
	Pixels(int width, int height, unsigned short fill)
		: Surface(width, height), Words(static_cast<std::size_t>(width * height), fill)
	{
	}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockX = x;
		LockY = y;
		return &Words[static_cast<std::size_t>(y * Width + x)];
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return Depth; }
	int GetPitch() const override { return Width * 2; }

	void Fill(unsigned short value) { std::fill(Words.begin(), Words.end(), value); }
	unsigned short At(int x, int y) const { return Words[static_cast<std::size_t>(y * Width + x)]; }

	std::vector<unsigned short> Words;
	int Locks = 0;
	int Unlocks = 0;
	int LockX = -1;
	int LockY = -1;
	int Depth = 2;
};

struct Sums
{
	long long Count;
	long long Total;
};

Sums Changed(std::vector<unsigned short> const & words, std::vector<unsigned short> const & before)
{
	Sums sums{0, 0};
	for (std::size_t i = 0; i < words.size(); ++i) {
		if (words[i] != before[i]) {
			++sums.Count;
			sums.Total += static_cast<long long>(i) * 31 + words[i];
		}
	}
	return sums;
}

Sums Changed(std::vector<unsigned short> const & words, unsigned short base)
{
	return Changed(words, std::vector<unsigned short>(words.size(), base));
}

bool Is(Sums const & sums, long long count, long long total)
{
	return sums.Count == count && sums.Total == total;
}

// The cell's bytes: the header, 900 picture bytes, 900 depth bytes, the
// extra picture's 24 and its 24 depth bytes.
std::vector<unsigned char> MakeCell(unsigned flags, unsigned char only = 0)
{
	std::vector<unsigned char> bytes(0x34 + 900 + 900 + 24 + 24);
	IsoTileCellImage header{};
	header.DepthOffset = 0x34 + 900;
	header.ExtraOffset = 0x34 + 1800;
	header.ExtraDepthOffset = 0x34 + 1824;
	header.ExtraX = 27;
	header.ExtraY = -3;
	header.ExtraWidth = 6;
	header.ExtraHeight = 4;
	header.Flags = flags;
	std::memcpy(bytes.data(), &header, sizeof header);
	for (int i = 0; i < 900; ++i) {
		bytes[static_cast<std::size_t>(0x34 + i)] = only != 0 ? only : static_cast<unsigned char>(1 + (i * 7) % 250);
		bytes[static_cast<std::size_t>(0x34 + 900 + i)] = static_cast<unsigned char>((i * 13) % 40);
	}
	for (int j = 0; j < 24; ++j) {
		bytes[static_cast<std::size_t>(0x34 + 1800 + j)] = static_cast<unsigned char>(j % 5 == 0 ? 0 : 100 + j);
		bytes[static_cast<std::size_t>(0x34 + 1824 + j)] = static_cast<unsigned char>(j);
	}
	return bytes;
}

// A tile file of two cells across as the loader leaves it in memory.
struct FileBlock
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[2];
};

struct Tile
{
	explicit Tile(unsigned flags, unsigned char only = 0) : First(MakeCell(flags, only))
	{
		Block.Header.CellsAcross = 2;
		Block.Header.CellsDown = 1;
		Block.Header.CellWidth = 60;
		Block.Header.CellHeight = 30;
		Block.Cells[0] = reinterpret_cast<IsoTileCellImage *>(First.data());
		Block.Cells[1] = reinterpret_cast<IsoTileCellImage *>(First.data());
		Type.Image = reinterpret_cast<SHPStruct *>(&Block.Header);
		Type.VariantCount = 1;
	}
	~Tile() { Type.Image = nullptr; }
	std::vector<unsigned char> First;
	FileBlock Block{};
	IsometricTileTypeClass Type;
};

// The view's alpha and depth buffers over surfaces of their own, ring
// starts `aStart` and `zStart` words in.
struct Buffers
{
	Buffers(int aStart = 0, int zStart = 0)
		: AStore(100, 60, 0x7F), ZStore(100, 60, 0xFFFF), SavedA(ABuffer::Instance), SavedZ(ZBuffer::Instance)
	{
		A.Bounds = RectangleStruct{0, 0, 100, 60};
		A.BufferPosition = aStart * 2;
		A.Surface = &AStore;
		A.BufferHead = AStore.Words.data();
		A.BufferTail = AStore.Words.data() + 6000;
		A.BufferSize = 12000;
		A.MaxValue = 0x8000;
		A.Width = 100;
		A.Height = 60;
		Z.Bounds = RectangleStruct{0, 0, 100, 60};
		Z.BufferOffset = zStart * 2;
		Z.Surface = &ZStore;
		Z.BufferHead = ZStore.Words.data();
		Z.BufferTail = ZStore.Words.data() + 6000;
		Z.BufferSize = 12000;
		Z.Unknown24 = 0x8000;
		Z.Width = 100;
		Z.Height = 60;
		ABuffer::Instance = &A;
		ZBuffer::Instance = &Z;
	}
	~Buffers()
	{
		ABuffer::Instance = SavedA;
		ZBuffer::Instance = SavedZ;
	}
	Pixels AStore;
	Pixels ZStore;
	ABuffer A;
	ZBuffer Z{};
	ABuffer * SavedA;
	ZBuffer * SavedZ;
};

RectangleStruct const Whole{0, 0, 100, 60};
LightConvertClass * light = nullptr;

void TestTables()
{
	long long skips = 0;
	long long offsets = 0;
	long long runs = 0;
	long long weighted = 0;
	for (int i = 0; i < 29 * 60; ++i) {
		skips += IsometricTileTypeClass::CellColumnSkip[i];
		offsets += IsometricTileTypeClass::CellPixelOffset[i];
	}
	for (int last = 0; last < 60; ++last) {
		for (int i = 0; i < 29 * 60; ++i) {
			runs += IsometricTileTypeClass::CellRuns[last][i];
			weighted += static_cast<long long>(i) * IsometricTileTypeClass::CellRuns[last][i];
		}
	}
	Check("tables: made", IsometricTileTypeClass::CellTablesMade);
	Check("tables: the sums", skips == 4270 && offsets == 786400 && runs == 701700 && weighted == 599778075);
	// By hand: row 0 starts at 28 with 4 pixels, row 14 is whole.
	Check("tables: row 0", IsometricTileTypeClass::CellColumnSkip[0] == 28 && IsometricTileTypeClass::CellColumnSkip[30] == 0
		&& IsometricTileTypeClass::CellPixelOffset[29] == 1 && IsometricTileTypeClass::CellRuns[59][0] == 4
		&& IsometricTileTypeClass::CellRuns[29][0] == 2);
	Check("tables: row 14", IsometricTileTypeClass::CellPixelOffset[14 * 60 + 5] == 425
		&& IsometricTileTypeClass::CellRuns[59][14 * 60 + 10] == 50 && IsometricTileTypeClass::CellRuns[10][14 * 60 + 20] == 0);
}

void TestPlain()
{
	Buffers buffers;
	Tile tile(0);
	Pixels screen(100, 60, 0xDEAD);
	int const tables = AlphaLightingRemapClass::Array.Count;
	tile.Type.DrawCell(light, 0, &screen, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	TestTables();
	Check("plain: 900 pixels", Is(Changed(screen.Words, 0xDEAD), 900, 83485100));
	Check("plain: the corner pixels", screen.At(38, 5) == 0x7F01 && screen.At(10, 19) == 0x7FBF);
	Check("plain: locked at (10, 5) once", screen.Locks == 1 && screen.Unlocks == 1 && screen.LockX == 10
		&& screen.LockY == 5);
	Check("plain: the alpha table released", AlphaLightingRemapClass::Array.Count == tables);

	// Clipped to {20, 10, 30, 12}: 340 pixels, locked at the clip's corner.
	Pixels clipped(100, 60, 0xDEAD);
	tile.Type.DrawCell(light, 0, &clipped, 10, 5, RectangleStruct{20, 10, 30, 12}, 0, 1000, false, 0, false, false,
		false, 0);
	Check("clipped: 340 pixels", Is(Changed(clipped.Words, 0xDEAD), 340, 28084230));
	Check("clipped: locked at (20, 10)", clipped.LockX == 20 && clipped.LockY == 10);

	// Wholly outside: nothing locked.
	Pixels outside(100, 60, 0xDEAD);
	tile.Type.DrawCell(light, 0, &outside, 10, 5, RectangleStruct{80, 0, 20, 60}, 0, 1000, false, 0, false, false,
		false, 0);
	Check("outside: nothing", outside.Locks == 0 && Is(Changed(outside.Words, 0xDEAD), 0, 0));
}

void TestDepth()
{
	// Level 2 at y 5: the adjust is (0x8000 - 5 - 30) - 30 = 32703; the
	// buffer holds 32723 left of x 40, 32708 from there.
	Buffers buffers;
	for (int y = 0; y < 60; ++y) {
		for (int x = 0; x < 100; ++x) {
			buffers.ZStore.Words[static_cast<std::size_t>(y * 100 + x)] = static_cast<unsigned short>(32703 + (x < 40 ? 20 : 5));
		}
	}
	std::vector<unsigned short> const before = buffers.ZStore.Words;
	Tile tile(2);
	Pixels screen(100, 60, 0xDEAD);
	tile.Type.DrawCell(light, 0, &screen, 10, 5, Whole, 2, 1000, true, 0, false, false, false, 0);
	Check("depth: 298 pixels", Is(Changed(screen.Words, 0xDEAD), 298, 27593032));
	Check("depth: 279 depths taken", Is(Changed(buffers.ZStore.Words, before), 279, 25798521));

	// Without depth bytes the depth is not used.
	Tile flat(0);
	Pixels plain(100, 60, 0xDEAD);
	buffers.ZStore.Fill(0);
	flat.Type.DrawCell(light, 0, &plain, 10, 5, Whole, 2, 1000, true, 0, false, false, false, 0);
	Check("no depth bytes: drawn plain", Is(Changed(plain.Words, 0xDEAD), 900, 83485100)
		&& Is(Changed(buffers.ZStore.Words, 0), 0, 0));
}

void TestFills()
{
	Drawing::HalfbrightMask = 0x7BEF;
	Buffers buffers;
	Tile tile(2);

	// Fill: depth 0 and colour 0x1234 / 2 & 0x7BEF = 0x090A.
	Pixels filled(100, 60, 0xDEAD);
	buffers.ZStore.Fill(0x1111);
	tile.Type.DrawCell(light, 0, &filled, 10, 5, Whole, 0, 1000, true, 0, true, false, false, 0x1234);
	Check("fill: the colour", Is(Changed(filled.Words, 0xDEAD), 900, 56194650) && filled.At(38, 5) == 0x090A);
	Check("fill: depth 0", Is(Changed(buffers.ZStore.Words, 0x1111), 900, 54112050) && buffers.ZStore.At(38, 5) == 0);

	// Blank: only the depth, 0xFFFF.
	Pixels blank(100, 60, 0xDEAD);
	buffers.ZStore.Fill(0x1111);
	tile.Type.DrawCell(light, 0, &blank, 10, 5, Whole, 0, 1000, true, 0, false, true, false, 0x1234);
	Check("blank: the surface untouched", Is(Changed(blank.Words, 0xDEAD), 0, 0));
	Check("blank: depth 0xFFFF", Is(Changed(buffers.ZStore.Words, 0x1111), 900, 113093550));

	// The checker board (no BlendedFog), clipped from row 3: every row
	// starts from the parity of the first drawn row's offset (24) plus the
	// rows skipped (3) and the row.
	RulesClass::Instance->BlendedFog = false;
	Pixels checker(100, 60, 0xDEAD);
	buffers.ZStore.Fill(0x1111);
	tile.Type.DrawCell(light, 0, &checker, 10, 5, RectangleStruct{0, 8, 100, 52}, 0, 1000, true, 0, false, false,
		true, 0x1234);
	Check("checker: every other pixel", Is(Changed(checker.Words, 0xDEAD), 438, 27819232));
	Check("checker: depth 0", Is(Changed(buffers.ZStore.Words, 0x1111), 876, 53611462));

	// Darkened (BlendedFog): the pixels behind depth 5 (left of x 40)
	// halved plus the colour, 0x7777 to 0x44B5; depth 0 everywhere.
	RulesClass::Instance->BlendedFog = true;
	Pixels dark(100, 60, 0x7777);
	for (int y = 0; y < 60; ++y) {
		for (int x = 0; x < 100; ++x) {
			buffers.ZStore.Words[static_cast<std::size_t>(y * 100 + x)] = static_cast<unsigned short>(x < 40 ? 5 : 0);
		}
	}
	std::vector<unsigned short> const before = buffers.ZStore.Words;
	tile.Type.DrawCell(light, 0, &dark, 10, 5, Whole, 0, 1000, true, 0, false, false, true, 0x1234);
	Check("darken: half the diamond", Is(Changed(dark.Words, 0x7777), 450, 34831265) && dark.At(30, 19) == 0x44B5
		&& dark.At(50, 19) == 0x7777);
	Check("darken: depth 0", Changed(buffers.ZStore.Words, before).Count == 450);
}

void TestExtra()
{
	Buffers buffers;
	Tile tile(1);
	Pixels screen(100, 60, 0xDEAD);
	tile.Type.DrawCell(light, 0, &screen, 10, 20, Whole, 0, 1000, false, 0, false, false, false, 0);
	Check("extra: the diamond and the extra picture", Is(Changed(screen.Words, 0xDEAD), 916, 126785210));
	Check("extra: its pixels, 0 left out", screen.At(38, 17) == 0x7F65 && screen.At(38, 20) == 0x7F77
		&& screen.At(37, 20) == 0x7F76 && screen.At(37, 17) == 0xDEAD);
	Check("extra: two locks", screen.Locks == 2 && screen.Unlocks == 2 && screen.LockX == 37 && screen.LockY == 17);

	Pixels clipped(100, 60, 0xDEAD);
	tile.Type.DrawCell(light, 0, &clipped, 10, 20, RectangleStruct{0, 18, 40, 42}, 0, 1000, false, 0, false, false,
		false, 0);
	Check("extra clipped", Is(Changed(clipped.Words, 0xDEAD), 457, 63166215) && clipped.LockX == 37
		&& clipped.LockY == 18);

	// Not for the fills.
	Pixels filled(100, 60, 0xDEAD);
	Tile both(3);
	both.Type.DrawCell(light, 0, &filled, 10, 20, Whole, 0, 1000, true, 0, true, false, false, 0);
	Check("extra: not with a fill", filled.Locks == 1);

	// With depth at level 2, y 20: adjust 32688; the buffer 32721.
	buffers.ZStore.Fill(32721);
	Pixels deep(100, 60, 0xDEAD);
	both.Type.DrawCell(light, 0, &deep, 10, 20, Whole, 2, 1000, true, 0, false, false, false, 0);
	Check("extra with depth", Is(Changed(deep.Words, 0xDEAD), 779, 107655421));
}

void TestRings()
{
	// The alpha ring starts 5,000 words in; its words from 3,000 on are
	// 0x3F: rows 5 to 9 read past the tail and come round.
	{
		Buffers buffers(5000, 0);
		for (int i = 0; i < 6000; ++i) {
			buffers.AStore.Words[static_cast<std::size_t>(i)] = static_cast<unsigned short>(i < 3000 ? 0x7F : 0x3F);
		}
		Tile tile(0);
		Pixels screen(100, 60, 0xDEAD);
		tile.Type.DrawCell(light, 0, &screen, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
		Check("alpha ring", Is(Changed(screen.Words, 0xDEAD), 900, 82502060) && screen.At(38, 5) == 0x3F01
			&& screen.At(38, 33) == 0x7F17);
	}
	// Both rings 5,000 words in, every depth passes.
	{
		Buffers buffers(5000, 5000);
		for (int i = 0; i < 6000; ++i) {
			buffers.AStore.Words[static_cast<std::size_t>(i)] = static_cast<unsigned short>(i < 3000 ? 0x7F : 0x3F);
		}
		Tile tile(2);
		Pixels screen(100, 60, 0xDEAD);
		tile.Type.DrawCell(light, 0, &screen, 10, 5, Whole, 0, 1000, true, 0, false, false, false, 0);
		Check("depth ring: the pixels", Is(Changed(screen.Words, 0xDEAD), 900, 82502060));
		Check("depth ring: the depths", Is(Changed(buffers.ZStore.Words, 0xFFFF), 900, 66849340));
	}
}

void TestChoices()
{
	Buffers buffers;
	// The variant chain: variant 1 (and 3, taken modulo 2) is the second
	// tile, every byte 0x55.
	Tile first(0);
	Tile second(0, 0x55);
	first.Type.VariantCount = 2;
	first.Type.NextVariant = &second.Type;
	Pixels screen(100, 60, 0xDEAD);
	first.Type.DrawCell(light, 0, &screen, 10, 5, Whole, 0, 1000, false, 3, false, false, false, 0);
	Check("variant 3: the second tile", screen.At(38, 5) == 0x7F55 && screen.At(10, 19) == 0x7F55);
	first.Type.NextVariant = nullptr;

	// The cell index is taken modulo the cell count; a missing cell draws
	// nothing and keeps its reference to the alpha table (quirk).
	int const tables = AlphaLightingRemapClass::Array.Count;
	Pixels modulo(100, 60, 0xDEAD);
	first.Block.Cells[1] = nullptr;
	first.Type.DrawCell(light, 3, &modulo, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	Check("cell 3 of 2: missing", modulo.Locks == 0);
	Check("cell missing: the table kept", AlphaLightingRemapClass::Array.Count == tables + 1
		&& AlphaLightingRemapClass::Array.Items[tables]->RefCount == 1);
	AlphaLightingRemapClass::Release(AlphaLightingRemapClass::Array.Items[tables]);
	first.Type.DrawCell(light, 2, &modulo, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	Check("cell 2 of 2: the first", modulo.Locks == 1 && modulo.At(38, 5) == 0x7F01);

	// No light, another depth, no picture: nothing.
	Pixels none(100, 60, 0xDEAD);
	first.Type.DrawCell(nullptr, 0, &none, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	none.Depth = 1;
	first.Type.DrawCell(light, 0, &none, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	none.Depth = 2;
	IsometricTileTypeClass empty;
	// One variant, as the executable's constructor gives every type (with
	// none it divides by zero first: FIX IsoTileVariantNoCount).
	empty.VariantCount = 1;
	empty.DrawCell(light, 0, &none, 10, 5, Whole, 0, 1000, false, 0, false, false, false, 0);
	Check("nothing without a light, at one byte a pixel, without a picture", none.Locks == 0
		&& AlphaLightingRemapClass::Array.Count == tables);

	// An intensity of 0 is alpha row 0: the table's word is 0.
	Pixels dim(100, 60, 0xDEAD);
	first.Type.DrawCell(light, 2, &dim, 10, 5, Whole, 0, 0, false, 0, false, false, false, 0);
	Check("intensity 0: the bytes alone", dim.At(38, 5) == 0x0001);
}

} // namespace

int main()
{
	LentRules rules;
	Pixels screen(1, 1, 0);
	BytePalette const palette{};
	light = new LightConvertClass(&palette, &palette, &screen, 1000, 1000, 1000, true, nullptr, 256);
	unsigned short * const colours = static_cast<unsigned short *>(light->FullColorData);
	for (int i = 0; i < 0x10000; ++i) {
		colours[i] = static_cast<unsigned short>(i);
	}
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = Whole;
	unsigned short const savedMask = Drawing::HalfbrightMask;

	Check("tables: not made before the first call", !IsometricTileTypeClass::CellTablesMade);
	TestPlain();
	TestDepth();
	TestFills();
	TestExtra();
	TestRings();
	TestChoices();

	Drawing::HalfbrightMask = savedMask;
	DSurface::ViewBounds = savedView;
	delete light;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
