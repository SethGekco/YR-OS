// VERIFIES 0x48E740 (ConvertClass::ConvertClass)
// VERIFIES 0x490400 (ConvertClass::~ConvertClass)
// VERIFIES 0x48EBF0 (ConvertClass::AllocateBlitters)
// VERIFIES 0x490490 (ConvertClass::DeleteBlitters)
// VERIFIES 0x490B90 (ConvertClass::SelectPlainBlitter)
// VERIFIES 0x490E50 (ConvertClass::SelectRLEBlitter)
// VERIFIES 0x491100 (ConvertClass::RepackAll)
// VERIFIES 0x72ADE0 (ConvertClass::CreateFromFile)
// VERIFIES 0x499DA0 (RLEBlitter::~RLEBlitter)
//
// ConvertClass (convert/convertclass.h) and the base of the run-length
// blitters.
//
// Where the expected values come from:
// - The constructor's tables: a small Python model of the constructor's
//   8-bit branch (the three loops, with models of ColorToHSV 0x6613A0,
//   HsvColor::ToRgb 0x517440 and ClosestPaletteIndex 0x626200) and of
//   Drawing::BuildShadedPalette 0x4BBB00 for the 16-bit branch, printed
//   into this file as arrays and FNV-1a hashes of each row. The palettes
//   are P[i] = (7 i + 3, 13 i + 50, 29 i + 101) and Q[i] = (5 i, 3 i + 17,
//   255 - i), each component modulo 256.
// - The blitter table: the class of every entry is the RTTI name of the
//   vtable the executable stores into the object (ledger/vtables.tsv) and
//   the arguments are the words it stores; the list below was printed from
//   the pseudocode of 0x48EBF0 by a script and its order of vtables checked
//   against the disassembly.
// - The selectors: the pseudocode of 0x490B90 and 0x490E50 itself, compiled
//   as C with every table read replaced by its offset, run over all 32,768
//   combinations of the fifteen flag bits the two functions test; the
//   hashes below are FNV-1a over the 1,024 entry numbers of each block of
//   combinations. The single cases are from the same run.
// - DeleteBlitters' order, RepackAll's pixels and CreateFromFile's bytes:
//   by hand (see each test).
#include "convert/convertclass.h"

#include "drawing/drawing.h"
#include "graphics/rlealphablitters.h"
#include "graphics/rleblitters.h"
#include "graphics/surface.h"
#include "graphics/xlatblitters.h"
#include "lighting/alphalightingremapclass.h"
#include "runtime/fixes.h"

#include <cstdint>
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

using Byte = unsigned char;
using Word = unsigned short;

// A surface of which only the pixel size matters.
class FakeSurface : public Surface
{
public:
	explicit FakeSurface(int bytesPerPixel) : BytesPerPixel(bytesPerPixel) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return BytesPerPixel; }
	int BytesPerPixel;
};

BytePalette MakeP()
{
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{static_cast<Byte>(i * 7 + 3), static_cast<Byte>(i * 13 + 50),
			static_cast<Byte>(i * 29 + 101)};
	}
	return palette;
}

BytePalette MakeQ()
{
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{static_cast<Byte>(i * 5), static_cast<Byte>(i * 3 + 17), static_cast<Byte>(255 - i)};
	}
	return palette;
}

unsigned Fnv(void const * data, std::size_t bytes)
{
	unsigned hash = 0x811C9DC5u;
	Byte const * p = static_cast<Byte const *>(data);
	for (std::size_t i = 0; i < bytes; ++i) {
		hash ^= p[i];
		hash *= 0x01000193u;
	}
	return hash;
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;
}

// ByteColorData for P (model).
Byte const ExpectedByteColor[256] = {
	0, 78, 0, 0, 0, 1, 41, 41, 42, 42, 43, 43, 44, 44, 45, 6,
	77, 16, 16, 194, 194, 194, 195, 235, 156, 236, 157, 237, 158, 238, 159, 239,
	200, 200, 201, 201, 16, 115, 115, 115, 37, 76, 77, 77, 78, 78, 79, 79,
	80, 80, 41, 121, 42, 122, 43, 123, 194, 194, 195, 156, 156, 157, 157, 158,
	158, 159, 159, 160, 200, 200, 201, 201, 202, 220, 221, 115, 76, 76, 77, 77,
	78, 78, 79, 79, 80, 41, 41, 42, 42, 43, 43, 44, 44, 45, 85, 156,
	16, 16, 157, 17, 194, 18, 195, 235, 236, 236, 237, 237, 238, 238, 221, 221,
	183, 183, 183, 77, 115, 115, 115, 115, 116, 156, 77, 157, 78, 158, 79, 159,
	80, 121, 121, 121, 122, 122, 16, 194, 194, 195, 235, 235, 236, 236, 237, 237,
	238, 238, 1, 41, 219, 42, 219, 43, 220, 44, 115, 115, 76, 77, 77, 78,
	78, 79, 79, 80, 80, 41, 121, 121, 122, 122, 123, 123, 124, 124, 16, 16,
	16, 16, 17, 17, 18, 18, 235, 41, 219, 219, 219, 220, 220, 221, 221, 6,
	6, 6, 77, 78, 194, 194, 115, 195, 156, 156, 157, 157, 158, 158, 159, 159,
	160, 200, 121, 201, 122, 16, 17, 17, 18, 18, 235, 77, 78, 78, 0, 79,
	0, 80, 1, 41, 42, 42, 43, 43, 44, 115, 115, 76, 156, 156, 157, 157,
	158, 158, 159, 159, 121, 121, 121, 122, 122, 123, 123, 124, 124, 235, 16, 95,
};

// FullColorData for P against Q with one shade (model).
Byte const ExpectedFullSingle[256] = {
	0, 104, 105, 108, 28, 9, 213, 212, 216, 218, 120, 67, 63, 68, 71, 231,
	176, 173, 175, 179, 86, 30, 28, 196, 200, 197, 139, 139, 133, 51, 51, 44,
	250, 240, 153, 153, 102, 103, 5, 9, 13, 211, 213, 112, 116, 120, 117, 118,
	52, 53, 227, 226, 227, 156, 76, 78, 80, 81, 8, 185, 187, 189, 190, 119,
	39, 40, 41, 44, 230, 148, 149, 148, 152, 154, 56, 3, 169, 174, 178, 167,
	112, 109, 111, 115, 22, 222, 220, 218, 136, 133, 75, 75, 69, 73, 244, 251,
	186, 176, 94, 98, 90, 39, 27, 201, 204, 199, 149, 134, 51, 51, 53, 54,
	157, 159, 163, 165, 165, 103, 12, 14, 15, 194, 205, 121, 123, 125, 126, 49,
	54, 232, 233, 236, 153, 79, 85, 84, 88, 90, 251, 195, 191, 196, 199, 102,
	48, 45, 52, 221, 214, 158, 156, 154, 72, 69, 11, 11, 175, 179, 180, 172,
	122, 112, 30, 34, 26, 231, 219, 137, 141, 135, 79, 70, 74, 78, 251, 194,
	177, 95, 99, 98, 99, 28, 204, 206, 207, 209, 134, 57, 59, 61, 62, 241,
	164, 164, 169, 172, 92, 20, 21, 20, 195, 199, 184, 131, 127, 132, 135, 39,
	36, 237, 239, 243, 150, 94, 92, 90, 94, 98, 203, 205, 205, 115, 116, 108,
	58, 52, 52, 226, 218, 164, 155, 73, 77, 80, 21, 176, 180, 184, 181, 182,
	113, 31, 35, 34, 239, 220, 140, 142, 143, 145, 72, 75, 79, 253, 254, 183,
};

// The same with three shades: the hash of each row and its entries 1 to 8.
unsigned const ExpectedFullThreeHash[3] = {0xC05E0C60, 0x504F444D, 0x613FBCB6};
Byte const ExpectedFullThreeHead[3][8] = {
	{165, 165, 165, 165, 165, 165, 165, 165},
	{104, 105, 108, 28, 9, 213, 212, 216},
	{165, 175, 105, 107, 19, 165, 173, 208},
};

// BuildShadedPalette of P, four rows, 565: the hash of each row (the words
// low byte first) and its entries 1 to 4.
unsigned const ExpectedShadedHash[4] = {0x4D7705C5, 0x19383063, 0x4B905097, 0xB7E5E429};
Word const ExpectedShadedHead[4][4] = {
	{0x0000, 0x0000, 0x0000, 0x0000},
	{0x014A, 0x098D, 0x09CF, 0x1212},
	{0x0A95, 0x133A, 0x1BBF, 0x2C3F},
	{0x13FF, 0x24DF, 0x359F, 0x3E7F},
};

int CountBlitters(ConvertClass const & c)
{
	int count = 0;
	for (Blitter * blitter : c.Blitters) {
		count += blitter != nullptr;
	}
	return count;
}

int CountRLE(ConvertClass const & c)
{
	int count = 0;
	for (RLEBlitter * blitter : c.RLEBlitters) {
		count += blitter != nullptr;
	}
	return count;
}

// Entry `index` is a B, and what it was given is right.
template <typename B, typename Fields>
void Is(ConvertClass const & c, int index, Fields fields)
{
	B * const blitter = dynamic_cast<B *>(c.Blitters[index]);
	char what[64];
	std::snprintf(what, sizeof what, "blitter %d class", index);
	Check(what, blitter != nullptr);
	if (blitter != nullptr) {
		std::snprintf(what, sizeof what, "blitter %d arguments", index);
		Check(what, fields(blitter));
	}
}

// The same for entry `index` of the run-length table.
template <typename B, typename Fields>
void IsRLE(ConvertClass const & c, int index, Fields fields)
{
	B * const blitter = dynamic_cast<B *>(c.RLEBlitters[index]);
	char what[64];
	std::snprintf(what, sizeof what, "run-length blitter %d class", index);
	Check(what, blitter != nullptr);
	if (blitter != nullptr) {
		std::snprintf(what, sizeof what, "run-length blitter %d arguments", index);
		Check(what, fields(blitter));
	}
}

void TestConstructEightBit()
{
	BytePalette const p = MakeP();
	BytePalette const q = MakeQ();
	FakeSurface surface(1);
	int const listed = ConvertClass::Array.Count;
	{
		// One shade, no blitters. A shade count below one is one.
		ConvertClass c(p, q, &surface, 0, true);
		Check("8-bit: pixel size", c.BytesPerPixel == 1);
		Check("8-bit: shade count floor", c.ShadeCount == 1);
		Check("8-bit: ByteColorData", c.ByteColorData != nullptr
			&& std::memcmp(c.ByteColorData, ExpectedByteColor, 256) == 0);
		Check("8-bit: FullColorData single", c.FullColorData != nullptr
			&& std::memcmp(c.FullColorData, ExpectedFullSingle, 256) == 0);
		Check("8-bit: PaletteData single", c.PaletteData == c.FullColorData);
		Check("8-bit: no blitters when skipped", CountBlitters(c) == 0 && CountRLE(c) == 0);
		Check("8-bit: masks left alone", c.HalfTranslucencyMask == 0 && c.QuatTranslucencyMask == 0);
		Check("8-bit: CurrentZRemap", c.CurrentZRemap == nullptr);
		Check("8-bit: listed", ConvertClass::Array.Count == listed + 1 && ConvertClass::Array.Items[listed] == &c);
	}
	Check("8-bit: unlisted by the destructor", ConvertClass::Array.Count == listed);
	{
		// Three shades, blitters made: the seven 8-bit ones.
		ConvertClass c(p, q, &surface, 3, false);
		Byte const * const full = static_cast<Byte const *>(c.FullColorData);
		Check("8-bit x3: shade count", c.ShadeCount == 3);
		Check("8-bit x3: ByteColorData", std::memcmp(c.ByteColorData, ExpectedByteColor, 256) == 0);
		for (int row = 0; row < 3; ++row) {
			Check("8-bit x3: row hash", Fnv(full + row * 256, 256) == ExpectedFullThreeHash[row]);
			Check("8-bit x3: row head", full[row * 256] == 0
				&& std::memcmp(full + row * 256 + 1, ExpectedFullThreeHead[row], 8) == 0);
		}
		// Row (3 - 1) / 2.
		Check("8-bit x3: PaletteData", c.PaletteData == full + 256);
		Byte * const table = static_cast<Byte *>(c.PaletteData);
		Byte * const bytes = c.ByteColorData;
		Check("8-bit x3: seven blitters", CountBlitters(c) == 7);
		Is<BlitPlainXlat<Byte>>(c, 0, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransXlat<Byte>>(c, 1, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransRemapDest<Byte>>(c, 2, [&](auto * b) { (void)b; return b->RemapDest == bytes; });
		Is<BlitTransZRemapXlat<Byte>>(c, 3, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		Is<BlitTransRemapXlat<Byte>>(c, 4, [&](auto * b) { (void)b; return b->RemapData == bytes && b->PaletteData == table; });
		Is<BlitTransRemapXlat<Byte>>(c, 5, [&](auto * b) { (void)b; return b->RemapData == bytes && b->PaletteData == table; });
		Is<BlitTransRemapXlat<Byte>>(c, 6, [&](auto * b) { (void)b; return b->RemapData == bytes && b->PaletteData == table; });
		// The 18 run-length blitters (wave 10b; graphics/rleblitters.h).
		Check("8-bit x3: 18 run-length entries", CountRLE(c) == 18);
		IsRLE<RLEBlitTransXlat<Byte>>(c, 0, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransRemapDest<Byte>>(c, 1, [&](auto * b) { return b->RemapDest == bytes; });
		IsRLE<RLEBlitTransZRemapXlat<Byte>>(c, 2, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		for (int i = 3; i < 6; ++i) {
			IsRLE<RLEBlitTransRemapXlat<Byte>>(c, i, [&](auto * b) { return b->RemapData == bytes && b->PaletteData == table; });
		}
		IsRLE<RLEBlitTransXlatZRead<Byte>>(c, 6, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransZRemapXlatZRead<Byte>>(c, 7, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		IsRLE<RLEBlitTransRemapDestZRead<Byte>>(c, 8, [&](auto * b) { return b->RemapDest == bytes; });
		for (int i = 9; i < 12; ++i) {
			IsRLE<RLEBlitTransRemapXlatZRead<Byte>>(c, i, [&](auto * b) { return b->RemapData == bytes && b->PaletteData == table; });
		}
		Check("8-bit x3: no warp entries", c.RLEBlitters[12] == nullptr && c.RLEBlitters[13] == nullptr
			&& c.RLEBlitters[14] == nullptr);
		IsRLE<RLEBlitTransXlatZReadWrite<Byte>>(c, 15, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransZRemapXlatZReadWrite<Byte>>(c, 16, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		IsRLE<RLEBlitTransRemapDestZReadWrite<Byte>>(c, 17, [&](auto * b) { return b->RemapDest == bytes; });
		for (int i = 18; i < 21; ++i) {
			IsRLE<RLEBlitTransRemapXlatZReadWrite<Byte>>(c, i, [&](auto * b) { return b->RemapData == bytes && b->PaletteData == table; });
		}
	}
	Check("8-bit x3: unlisted", ConvertClass::Array.Count == listed);
}

void TestConstructSixteenBit()
{
	BytePalette const p = MakeP();
	BytePalette const q = MakeQ();
	FakeSurface surface(2);
	Set565();
	int const listed = ConvertClass::Array.Count;
	int const alphaTables = AlphaLightingRemapClass::Array.Count;
	{
		ConvertClass c(p, q, &surface, 4, false);
		Word * const whole = static_cast<Word *>(c.FullColorData);
		Check("16-bit: pixel size", c.BytesPerPixel == 2);
		Check("16-bit: shade count", c.ShadeCount == 4);
		Check("16-bit: no ByteColorData", c.ByteColorData == nullptr);
		for (int row = 0; row < 4; ++row) {
			Check("16-bit: row hash", Fnv(whole + row * 256, 512) == ExpectedShadedHash[row]);
			Check("16-bit: row head", std::memcmp(whole + row * 256 + 1, ExpectedShadedHead[row], 8) == 0);
		}
		// Row (4 - 1) / 2.
		Check("16-bit: PaletteData", c.PaletteData == whole + 256);
		Check("16-bit: masks", c.HalfTranslucencyMask == 0x7BEF && c.QuatTranslucencyMask == 0x39E7);
		Check("16-bit: listed", ConvertClass::Array.Count == listed + 1 && ConvertClass::Array.Items[listed] == &c);

		Word * const table = static_cast<Word *>(c.PaletteData);
		Word const half = 0x7BEF;
		Word const quarter = 0x39E7;
		// One lighting table of four levels, a reference for each of the
		// 39 alpha blitters (21 plain, 18 run-length).
		Check("16-bit: alpha table made", AlphaLightingRemapClass::Array.Count == alphaTables + 1);
		AlphaLightingRemapClass * const alpha = AlphaLightingRemapClass::Array.Items[alphaTables];
		Check("16-bit: alpha table", alpha->IntensityCount == 4 && alpha->RefCount == 39);
		Check("16-bit: fifty blitters", CountBlitters(c) == 50);
		Is<BlitPlainXlat<Word>>(c, 0, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransXlat<Word>>(c, 1, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransDarken<Word>>(c, 2, [&](auto * b) { (void)b; return b->Mask == half; });
		Is<BlitTransZRemapXlat<Word>>(c, 3, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		Is<BlitTransLucent75<Word>>(c, 4, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitTransLucent50<Word>>(c, 5, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitTransLucent25<Word>>(c, 6, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitPlainXlatZRead<Word>>(c, 7, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransXlatZRead<Word>>(c, 8, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransDarkenZRead<Word>>(c, 9, [&](auto * b) { (void)b; return b->Mask == half; });
		Is<BlitTransZRemapXlatZRead<Word>>(c, 10, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		Is<BlitTransLucent75ZRead<Word>>(c, 11, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitTransLucent50ZRead<Word>>(c, 12, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitTransLucent25ZRead<Word>>(c, 13, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitTransLucent75ZReadWarp<Word>>(c, 14, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitTransLucent50ZReadWarp<Word>>(c, 15, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitTransLucent25ZReadWarp<Word>>(c, 16, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitPlainXlatZReadWrite<Word>>(c, 17, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransXlatZReadWrite<Word>>(c, 18, [&](auto * b) { (void)b; return b->PaletteData == table; });
		Is<BlitTransDarkenZReadWrite<Word>>(c, 19, [&](auto * b) { (void)b; return b->Mask == half; });
		Is<BlitTransZRemapXlatZReadWrite<Word>>(c, 20, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		Is<BlitTransLucent75ZReadWrite<Word>>(c, 21, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitTransLucent50ZReadWrite<Word>>(c, 22, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitTransLucent25ZReadWrite<Word>>(c, 23, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == quarter; });
		Is<BlitPlainXlatAlpha<Word>>(c, 24, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransXlatAlpha<Word>>(c, 25, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransZRemapXlatAlpha<Word>>(c, 26, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransLucent75Alpha<Word>>(c, 27, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransLucent50Alpha<Word>>(c, 28, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		Is<BlitTransLucent25Alpha<Word>>(c, 29, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransXlatWriteAlpha<Word>>(c, 30, [&](auto * b) { (void)b; return true; });
		Is<BlitTransXlatMultWriteAlpha<Word>>(c, 31, [&](auto * b) { (void)b; return true; });
		Is<BlitTranslucentWriteAlpha<Word>>(c, 32, [&](auto * b) { (void)b; return b->PaletteData == whole; });
		Is<BlitTranslucent50NonzeroAlpha<Word>>(c, 33, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitTranslucent50ZeroAlpha<Word>>(c, 34, [&](auto * b) { (void)b; return b->PaletteData == table && b->Mask == half; });
		Is<BlitPlainXlatAlpha<Word>>(c, 35, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransXlatAlphaZRead<Word>>(c, 36, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransZRemapXlatAlphaZRead<Word>>(c, 37, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransLucent75AlphaZRead<Word>>(c, 38, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransLucent50AlphaZRead<Word>>(c, 39, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		Is<BlitTransLucent25AlphaZRead<Word>>(c, 40, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransLucent75AlphaZReadWarp<Word>>(c, 41, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransLucent50AlphaZReadWarp<Word>>(c, 42, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		Is<BlitTransLucent25AlphaZReadWarp<Word>>(c, 43, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitPlainXlatAlpha<Word>>(c, 44, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransXlatAlphaZReadWrite<Word>>(c, 45, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransZRemapXlatAlphaZReadWrite<Word>>(c, 46, [&](auto * b) { (void)b; return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		Is<BlitTransLucent75AlphaZReadWrite<Word>>(c, 47, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		Is<BlitTransLucent50AlphaZReadWrite<Word>>(c, 48, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		Is<BlitTransLucent25AlphaZReadWrite<Word>>(c, 49, [&](auto * b) { (void)b; return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		// The 21 run-length blitters without the alpha buffer
		// (graphics/rleblitters.h), then the 18 with it
		// (graphics/rlealphablitters.h); by hand from the disassembly's
		// stores and vtables.
		Check("16-bit: 39 run-length entries", CountRLE(c) == 39);
		IsRLE<RLEBlitTransXlat<Word>>(c, 0, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransDarken<Word>>(c, 1, [&](auto * b) { return b->Mask == half; });
		IsRLE<RLEBlitTransZRemapXlat<Word>>(c, 2, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		IsRLE<RLEBlitTransLucent75<Word>>(c, 3, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50<Word>>(c, 4, [&](auto * b) { return b->PaletteData == table && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25<Word>>(c, 5, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransXlatZRead<Word>>(c, 6, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransZRemapXlatZRead<Word>>(c, 7, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		IsRLE<RLEBlitTransDarkenZRead<Word>>(c, 8, [&](auto * b) { return b->Mask == half; });
		IsRLE<RLEBlitTransLucent75ZRead<Word>>(c, 9, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50ZRead<Word>>(c, 10, [&](auto * b) { return b->PaletteData == table && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25ZRead<Word>>(c, 11, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent75ZReadWarp<Word>>(c, 12, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50ZReadWarp<Word>>(c, 13, [&](auto * b) { return b->PaletteData == table && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25ZReadWarp<Word>>(c, 14, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransXlatZReadWrite<Word>>(c, 15, [&](auto * b) { return b->PaletteData == table; });
		IsRLE<RLEBlitTransZRemapXlatZReadWrite<Word>>(c, 16, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == table; });
		IsRLE<RLEBlitTransDarkenZReadWrite<Word>>(c, 17, [&](auto * b) { return b->Mask == half; });
		IsRLE<RLEBlitTransLucent75ZReadWrite<Word>>(c, 18, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50ZReadWrite<Word>>(c, 19, [&](auto * b) { return b->PaletteData == table && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25ZReadWrite<Word>>(c, 20, [&](auto * b) { return b->PaletteData == table && b->Mask == quarter; });
		IsRLE<RLEBlitTransXlatAlpha<Word>>(c, 21, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransZRemapXlatAlpha<Word>>(c, 22, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransLucent75Alpha<Word>>(c, 23, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50Alpha<Word>>(c, 24, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25Alpha<Word>>(c, 25, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransXlatAlphaZRead<Word>>(c, 26, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransZRemapXlatAlphaZRead<Word>>(c, 27, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransLucent75AlphaZRead<Word>>(c, 28, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50AlphaZRead<Word>>(c, 29, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25AlphaZRead<Word>>(c, 30, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent75AlphaZReadWarp<Word>>(c, 31, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50AlphaZReadWarp<Word>>(c, 32, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25AlphaZReadWarp<Word>>(c, 33, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransXlatAlphaZReadWrite<Word>>(c, 34, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransZRemapXlatAlphaZReadWrite<Word>>(c, 35, [&](auto * b) { return b->Remap == &c.CurrentZRemap && b->PaletteData == whole && b->AlphaRemapper == alpha; });
		IsRLE<RLEBlitTransLucent75AlphaZReadWrite<Word>>(c, 36, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
		IsRLE<RLEBlitTransLucent50AlphaZReadWrite<Word>>(c, 37, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == half; });
		IsRLE<RLEBlitTransLucent25AlphaZReadWrite<Word>>(c, 38, [&](auto * b) { return b->PaletteData == whole && b->AlphaRemapper == alpha && b->Mask == quarter; });
	}
	// The destructor frees the blitters, and with the last reference the
	// lighting table goes.
	Check("16-bit: unlisted", ConvertClass::Array.Count == listed);
	Check("16-bit: alpha table released", AlphaLightingRemapClass::Array.Count == alphaTables);
	{
		// Skipped: the rows are left for the caller (zero here), nothing
		// is made, the masks are still copied.
		ConvertClass c(p, q, &surface, 5, true);
		Word const * const whole = static_cast<Word const *>(c.FullColorData);
		bool allZero = true;
		for (int i = 0; i < 5 * 256; ++i) {
			allZero = allZero && whole[i] == 0;
		}
		Check("16-bit skipped: rows", allZero);
		Check("16-bit skipped: PaletteData", c.PaletteData == whole + 2 * 256);
		Check("16-bit skipped: masks", c.HalfTranslucencyMask == 0x7BEF && c.QuatTranslucencyMask == 0x39E7);
		Check("16-bit skipped: no blitters", CountBlitters(c) == 0 && CountRLE(c) == 0);
		Check("16-bit skipped: no alpha table", AlphaLightingRemapClass::Array.Count == alphaTables);
	}
}

void TestArrayOrder()
{
	BytePalette const p = MakeP();
	FakeSurface surface(2);
	int const listed = ConvertClass::Array.Count;
	ConvertClass * const a = new ConvertClass(p, p, &surface, 1, true);
	ConvertClass * const b = new ConvertClass(p, p, &surface, 1, true);
	ConvertClass * const c = new ConvertClass(p, p, &surface, 1, true);
	Check("array: three listed in order", ConvertClass::Array.Count == listed + 3
		&& ConvertClass::Array.Items[listed] == a && ConvertClass::Array.Items[listed + 1] == b
		&& ConvertClass::Array.Items[listed + 2] == c);
	// The destructor through the base pointer closes the gap.
	delete a;
	Check("array: first removed", ConvertClass::Array.Count == listed + 2
		&& ConvertClass::Array.Items[listed] == b && ConvertClass::Array.Items[listed + 1] == c);
	// One that is not listed any more leaves the others alone.
	ConvertClass::Array.RemoveItem(listed + 1);
	delete c;
	Check("array: unlisted one destroyed", ConvertClass::Array.Count == listed + 1
		&& ConvertClass::Array.Items[listed] == b);
	delete b;
	Check("array: empty again", ConvertClass::Array.Count == listed);
}

// Blitters that say when they are destroyed.
std::vector<int> Destroyed;

class RecordingBlitter : public Blitter
{
public:
	explicit RecordingBlitter(int id) : Id(id) {}
	~RecordingBlitter() override { Destroyed.push_back(Id); }
	void Blit_Copy(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int) override {}
	void Blit_Copy_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override {}
	void Blit_Move(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int) override {}
	void Blit_Move_Tinted(void *, unsigned char *, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override {}
	int Id;
};

class RecordingRLEBlitter : public RLEBlitter
{
public:
	explicit RecordingRLEBlitter(int id) : Id(id) {}
	~RecordingRLEBlitter() override { Destroyed.push_back(Id); }
	void Blit_Copy(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int,
		unsigned char *) override {}
	void Blit_Copy_Tinted(void *, unsigned char *, int, int, int, unsigned short *, unsigned short *, int, int,
		unsigned char *, unsigned short) override {}
	int Id;
};

void TestDeleteBlitters()
{
	BytePalette const p = MakeP();
	FakeSurface surface(2);
	ConvertClass c(p, p, &surface, 1, true);
	// Entry n of the plain table is recorder n, entry n of the run-length
	// table recorder 100 + n; two entries of each are left empty.
	for (int i = 0; i < 50; ++i) {
		c.Blitters[i] = (i == 5 || i == 31) ? nullptr : new RecordingBlitter(i);
	}
	for (int i = 0; i < 39; ++i) {
		c.RLEBlitters[i] = (i == 0 || i == 20) ? nullptr : new RecordingRLEBlitter(100 + i);
	}
	Destroyed.clear();
	c.DeleteBlitters();
	// By hand from the pseudocode's order of offsets: +0x08 to +0x7C, then
	// +0x8C, +0x90, +0x80, +0x84, +0x88, then +0x94 to +0xCC, then +0xD0
	// to +0x168.
	std::vector<int> expected;
	for (int i = 0; i < 30; ++i) {
		expected.push_back(i);
	}
	expected.push_back(33);
	expected.push_back(34);
	expected.push_back(30);
	expected.push_back(31);
	expected.push_back(32);
	for (int i = 35; i < 50; ++i) {
		expected.push_back(i);
	}
	for (int i = 0; i < 39; ++i) {
		expected.push_back(100 + i);
	}
	std::vector<int> present;
	for (int id : expected) {
		if (id != 5 && id != 31 && id != 100 && id != 120) {
			present.push_back(id);
		}
	}
	Check("delete: every blitter destroyed once, in the executable's order", Destroyed == present);
	Check("delete: tables cleared", CountBlitters(c) == 0 && CountRLE(c) == 0);
	// Again on empty tables: nothing.
	Destroyed.clear();
	c.DeleteBlitters();
	Check("delete: empty tables", Destroyed.empty());

	// The run-length base's destructor (slot 0): a blitter destroyed
	// through the base pointer runs its own destructor.
	RLEBlitter * const lone = new RecordingRLEBlitter(7);
	Destroyed.clear();
	delete lone;
	Check("RLEBlitter: destroyed through the base", Destroyed == std::vector<int>{7});
}

// The selectors' answers over all combinations of the fifteen bits, in
// blocks of 1,024 (see the top of the file).
unsigned const FlagBits[15] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x100, 0x800, 0x1000, 0x2000, 0x4000, 0x8000,
	0x10000, 0x20000};

unsigned const PlainHashes[32] = {
	0x6459AAB9, 0xCBE30245, 0xEF825B05, 0xEF825B05, 0xD5C83735, 0xCBE30245, 0xEF825B05, 0xEF825B05,
	0x00D35481, 0xCBE30245, 0xEF825B05, 0xEF825B05, 0xAB928205, 0xCBE30245, 0xEF825B05, 0xEF825B05,
	0xB0C089F1, 0xCBE30245, 0xEF825B05, 0xEF825B05, 0x7B596EF5, 0xCBE30245, 0xEF825B05, 0xEF825B05,
	0x00D35481, 0xCBE30245, 0xEF825B05, 0xEF825B05, 0xAB928205, 0xCBE30245, 0xEF825B05, 0xEF825B05,
};

unsigned const RLEHashes[32] = {
	0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85, 0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85,
	0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85, 0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85,
	0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85, 0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85,
	0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85, 0xD5742DC5, 0x2E63A145, 0x3FD88B85, 0x3FD88B85,
};

// flags, plain entry, run-length entry.
struct SelectCase
{
	unsigned Flags;
	int Plain;
	int RLE;
};

SelectCase const SelectCases[] = {
	{0x0, 1, 0},       // nothing: transparent
	{0x20, 0, 0},      // Plain
	{0x1, 2, 1},       // Darken
	{0x4, 5, 4},       // 50 %
	{0x6, 4, 3},       // 75 %
	{0x2, 6, 5},       // 25 %
	{0x10, 3, 2},      // ZRemap
	{0x800, 25, 21},   // Alpha
	{0x820, 24, 21},   // Plain | Alpha
	{0x3020, 8, 6},    // Plain with the depth test: the transparent one (kept)
	{0x4020, 18, 15},  // Plain, depth read and write: the transparent one
	{0x300C, 15, 13},  // 50 %, depth test, Warp
	{0x4810, 46, 35},  // ZRemap | Alpha | ZReadWrite
	{0x10004, 34, 4},  // 50 % | Zero
	{0x20004, 33, 4},  // 50 % | Nonzero
	{0x8000, 30, 0},   // bf_8000: write alpha
	{0x100, 31, 0},    // MultiPass
	{0x40, 32, 0},     // bf_040
	{0x1000, 8, 6},    // either depth-test bit alone
	{0x2000, 8, 6},
	{0x3800, 36, 26},  // Alpha with the depth test
	{0x680, 1, 0},     // bits neither function reads
};

int PlainIndex(ConvertClass & c, unsigned flags)
{
	Blitter * const answer = c.SelectPlainBlitter(static_cast<BlitterFlags>(flags));
	for (int i = 0; i < 50; ++i) {
		if (c.Blitters[i] == answer) {
			return i;
		}
	}
	return -1;
}

int RLEIndex(ConvertClass & c, unsigned flags)
{
	RLEBlitter * const answer = c.SelectRLEBlitter(static_cast<BlitterFlags>(flags));
	for (int i = 0; i < 39; ++i) {
		if (c.RLEBlitters[i] == answer) {
			return i;
		}
	}
	return -1;
}

void TestSelect()
{
	BytePalette const p = MakeP();
	FakeSurface surface(2);
	Set565();
	ConvertClass c(p, p, &surface, 2, true);
	// With no blitters the first question makes them.
	Check("select: none before", CountBlitters(c) == 0);
	Blitter * const first = c.SelectPlainBlitter(BlitterFlags::Plain);
	Check("select: made on demand", CountBlitters(c) == 50 && first != nullptr && first == c.Blitters[0]);
	// The run-length selector looks at the plain table's first entry too.
	c.DeleteBlitters();
	c.SelectRLEBlitter(BlitterFlags::None);
	Check("select: made on demand by the run-length selector", CountBlitters(c) == 50);
	// Both tables are full, every entry an object of its own, so an
	// answer names its entry.
	Check("select: run-length made on demand", CountRLE(c) == 39);
	for (SelectCase const & one : SelectCases) {
		char what[64];
		std::snprintf(what, sizeof what, "select: plain for flags 0x%X", one.Flags);
		Check(what, PlainIndex(c, one.Flags) == one.Plain);
		std::snprintf(what, sizeof what, "select: run-length for flags 0x%X", one.Flags);
		Check(what, RLEIndex(c, one.Flags) == one.RLE);
	}
	bool used[50] = {};
	for (int block = 0; block < 32; ++block) {
		unsigned plainHash = 0x811C9DC5u;
		unsigned rleHash = 0x811C9DC5u;
		for (int n = block * 1024; n < (block + 1) * 1024; ++n) {
			unsigned flags = 0;
			for (int k = 0; k < 15; ++k) {
				if ((n >> k) & 1) {
					flags |= FlagBits[k];
				}
			}
			int const plain = PlainIndex(c, flags);
			if (plain >= 0) {
				used[plain] = true;
			}
			plainHash = (plainHash ^ static_cast<unsigned>(plain & 0xFF)) * 0x01000193u;
			rleHash = (rleHash ^ static_cast<unsigned>(RLEIndex(c, flags) & 0xFF)) * 0x01000193u;
		}
		char what[64];
		std::snprintf(what, sizeof what, "select: plain block %d", block);
		Check(what, plainHash == PlainHashes[block]);
		std::snprintf(what, sizeof what, "select: run-length block %d", block);
		Check(what, rleHash == RLEHashes[block]);
	}
	// Four entries are never answered: the plain blitters with a depth
	// test (a plain draw with a depth test gets the transparent one).
	Check("select: entries 7, 17, 35 and 44 are never answered", !used[7] && !used[17] && !used[35] && !used[44]);
	Destroyed.clear();
}

void TestRepackAll()
{
	BytePalette const p = MakeP();
	FakeSurface eight(1);
	FakeSurface sixteen(2);
	Set565();
	ConvertClass byteConvert(p, p, &eight, 1, true);
	ConvertClass a(p, p, &sixteen, 2, true);
	ConvertClass b(p, p, &sixteen, 1, true);
	Byte byteBefore[256];
	std::memcpy(byteBefore, byteConvert.FullColorData, 256);
	Word * const rowsA = static_cast<Word *>(a.FullColorData);
	Word * const rowsB = static_cast<Word *>(b.FullColorData);
	// Pixels of a 555 display (red at bit 10, green at 5, blue at 0, three
	// bits dropped from each).
	rowsA[0] = 0x7FFF;
	rowsA[1] = 0x1234;
	rowsA[2] = 0x8000;
	rowsA[255] = 0x03E0;
	rowsA[256] = 0x7FFF; // the second row
	rowsB[7] = 0x001F;
	// The display has since become 565 with other masks.
	Drawing::HalfbrightMask = 0x1111;
	Drawing::QuarterbrightMask = 0x2222;
	Check("repack: no blitters before", CountBlitters(a) == 0);
	ConvertClass::RepackAll(3, 10, 3, 5, 3, 0);
	// By hand. 0x7FFF: red (0x7FFF >> 10) = 0x1F, << 3 = 0xF8; green
	// (0x7FFF >> 5) = 0x3FF, low byte 0xFF, << 3 kept in a byte = 0xF8;
	// blue 0xFF << 3 = 0xF8. 565: 0xF8 >> 3 << 11 = 0xF800, 0xF8 >> 2 << 5
	// = 0x07C0, 0xF8 >> 3 = 0x1F: 0xFFDF.
	Check("repack: white", rowsA[0] == 0xFFDF);
	// 0x1234: red 4 -> 0x20, green 0x11 -> 0x88, blue 0x14 -> 0xA0; 565:
	// 0x2000 | 0x0440 | 0x14.
	Check("repack: 0x1234", rowsA[1] == 0x2454);
	// 0x8000: the bit above red: (0x8000 >> 10) = 0x20, << 3 falls out of
	// the byte.
	Check("repack: unused bit", rowsA[2] == 0x0000);
	// 0x03E0: green 0x1F -> 0xF8 -> 0x07C0.
	Check("repack: green", rowsA[255] == 0x07C0);
	Check("repack: only the first row", rowsA[256] == 0x7FFF);
	// 0x001F: blue 0x1F -> 0xF8 -> 0x1F.
	Check("repack: second object", rowsB[7] == 0x001F && rowsB[0] == 0);
	Check("repack: 8-bit object untouched", std::memcmp(byteBefore, byteConvert.FullColorData, 256) == 0
		&& CountBlitters(byteConvert) == 0 && byteConvert.HalfTranslucencyMask == 0);
	Check("repack: masks copied", a.HalfTranslucencyMask == 0x1111 && a.QuatTranslucencyMask == 0x2222
		&& b.HalfTranslucencyMask == 0x1111);
	// The blitters are made anew with the new masks.
	Check("repack: blitters made", CountBlitters(a) == 50 && CountBlitters(b) == 50);
	BlitTransDarken<Word> * const darken = dynamic_cast<BlitTransDarken<Word> *>(a.Blitters[2]);
	Check("repack: new mask in the blitters", darken != nullptr && darken->Mask == 0x1111);

	// A shift count of the register's width or more leaves nothing: red
	// shifted right by 16 is 0; a left shift of 8 empties the byte (green
	// here); counts are taken modulo 32 (blue: 32 is 0).
	rowsA[0] = 0x7FFF;
	ConvertClass::RepackAll(3, 16, 8, 5, 3, 32);
	// blue: (0x7FFF >> 0) low byte 0xFF << 3 = 0xF8 -> 0x1F.
	Check("repack: wide counts", rowsA[0] == 0x001F);
	Set565();
}

void TestCreateFromFile()
{
	FakeSurface alternate(2);
	Set565();
	ScreenSurface::Alternate = &alternate;
	char const * const name = "w10x_convert_test.pal";
	{
		// 768 bytes: component c of colour i is (i + 3 c) modulo 64, and
		// colour 5's are 0x3F, 0x40, 0xFF (the last two lose bits to the
		// shift).
		Byte file[768];
		for (int i = 0; i < 256; ++i) {
			for (int c = 0; c < 3; ++c) {
				file[i * 3 + c] = static_cast<Byte>((i + 3 * c) % 64);
			}
		}
		file[15] = 0x3F;
		file[16] = 0x40;
		file[17] = 0xFF;
		std::FILE * const out = std::fopen(name, "wb");
		Check("file: written", out != nullptr && std::fwrite(file, 1, 768, out) == 768);
		if (out != nullptr) {
			std::fclose(out);
		}
	}
	int const listed = ConvertClass::Array.Count;
	BytePalette * palette = nullptr;
	ConvertClass * convert = nullptr;
	ConvertClass::CreateFromFile(name, palette, convert);
	Check("file: both made", palette != nullptr && convert != nullptr);
	if (palette != nullptr && convert != nullptr) {
		bool right = true;
		for (int i = 0; i < 256; ++i) {
			if (i == 5) {
				continue;
			}
			ColorStruct const & entry = palette->Entries[i];
			right = right && entry.R == (i % 64) * 4 && entry.G == ((i + 3) % 64) * 4 && entry.B == ((i + 6) % 64) * 4;
		}
		Check("file: components shifted left by two", right);
		// 0x3F << 2 = 0xFC; 0x40 << 2 = 0x100 -> 0x00; 0xFF << 2 -> 0xFC.
		Check("file: the shifted byte keeps eight bits", palette->Entries[5].R == 0xFC && palette->Entries[5].G == 0x00
			&& palette->Entries[5].B == 0xFC);
		Check("file: one shade on the alternate surface", convert->ShadeCount == 1 && convert->BytesPerPixel == 2);
		Check("file: blitters made", CountBlitters(*convert) == 50);
		Check("file: listed", ConvertClass::Array.Count == listed + 1 && ConvertClass::Array.Items[listed] == convert);
		// The single row is the palette as the display packs it (row 0 of
		// one: the colours as they are). Colour 1 is (4, 16, 28): 565
		// gives 0 | (16 >> 2 << 5) | (28 >> 3) = 0x0083.
		Check("file: the row is the palette", static_cast<Word const *>(convert->FullColorData)[1] == 0x0083);
	}
	delete convert;
	delete palette;
	Check("file: unlisted", ConvertClass::Array.Count == listed);

	if constexpr (Fixes::Enabled) {
		// A file of ten bytes: three colours and one component; the
		// executable reads on past the block, FIX PaletteFileShort leaves
		// the rest black.
		{
			Byte const file[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
			std::FILE * const out = std::fopen(name, "wb");
			if (out != nullptr) {
				std::fwrite(file, 1, 10, out);
				std::fclose(out);
			}
		}
		palette = nullptr;
		convert = nullptr;
		ConvertClass::CreateFromFile(name, palette, convert);
		Check("short file: both made (fixed)", palette != nullptr && convert != nullptr);
		if (palette != nullptr) {
			Check("short file: what there is (fixed)", palette->Entries[0].R == 4 && palette->Entries[2].B == 36
				&& palette->Entries[3].R == 40);
			Check("short file: the rest is black (fixed)", palette->Entries[3].G == 0 && palette->Entries[3].B == 0
				&& palette->Entries[255].R == 0);
		}
		delete convert;
		delete palette;
	}
	std::remove(name);

	// No such file: neither result is touched.
	BytePalette * const palettePlaceholder = reinterpret_cast<BytePalette *>(static_cast<std::uintptr_t>(0x1234));
	ConvertClass * const convertPlaceholder = reinterpret_cast<ConvertClass *>(static_cast<std::uintptr_t>(0x5678));
	palette = palettePlaceholder;
	convert = convertPlaceholder;
	ConvertClass::CreateFromFile("w10x_no_such_file.pal", palette, convert);
	Check("missing file: nothing stored", palette == palettePlaceholder && convert == convertPlaceholder
		&& ConvertClass::Array.Count == listed);
	ScreenSurface::Alternate = nullptr;
}

} // namespace

int main()
{
	TestConstructEightBit();
	TestConstructSixteenBit();
	TestArrayOrder();
	TestDeleteBlitters();
	TestSelect();
	TestRepackAll();
	TestCreateFromFile();
	if (failures == 0) {
		std::printf("w10x_convert_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
