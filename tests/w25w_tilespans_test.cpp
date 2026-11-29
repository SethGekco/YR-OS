// The two tile span drawers (isotiletype/tilespans.h, wave 25a): hand-
// written assembly without source, tested over small buffers. Expected
// values come from a Python model of the instructions (over a flat byte
// memory holding the block at its offsets: the byte compares of the
// counts, the 16-bit depth compare, the shade word's low byte replaced by
// the pixel, the pointers moved as the assembly moves them). Buffers:
// depth word i = 0x100 + 7i, alpha word i = i % 3, pixel i = 0x10 + i,
// depth source i = 3i & 0x3F, shade k = 0x100 (k + 1) | 0x5A, palette
// entry e = e ^ 0xA5A5, left skip j = j % 5 - 1, right skip j = (j % 3) * 2;
// skips of 2 depth words, 1 alpha word and 4 destination bytes a row.
// Covered: the masked drawer (a mask with holes; the depth test failing;
// both clip skips), the keyed one (every pixel; the depth test failing; a
// pixel of 0; the source skip).
// VERIFIES 0x7C60C0
// VERIFIES 0x7C61CF
#include "isotiletype/tilespans.h"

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

unsigned short Depth[64];
unsigned short Alpha[64];
unsigned short Dest[64];
unsigned char Pixels[64];
unsigned char DepthSource[64];
unsigned char Mask[64];
unsigned short Shades[3];
unsigned short Palette[0x400];
int LeftSkips[400];
int RightSkips[400];

TileSpanTag Fresh(int width, int height, int base, int sourceSkip = 0)
{
	for (int i = 0; i < 64; ++i) {
		Depth[i] = static_cast<unsigned short>(0x100 + 7 * i);
		Alpha[i] = static_cast<unsigned short>(i % 3);
		Dest[i] = 0xEEEE;
		Pixels[i] = static_cast<unsigned char>(0x10 + i);
		DepthSource[i] = static_cast<unsigned char>((3 * i) & 0x3F);
		Mask[i] = 0;
	}
	for (int k = 0; k < 3; ++k) {
		Shades[k] = static_cast<unsigned short>((0x100 * (k + 1)) | 0x5A);
	}
	for (int e = 0; e < 0x400; ++e) {
		Palette[e] = static_cast<unsigned short>(e ^ 0xA5A5);
	}
	for (int j = 0; j < 400; ++j) {
		LeftSkips[j] = j % 5 - 1;
		RightSkips[j] = (j % 3) * 2;
	}
	TileSpanTag block;
	std::memset(&block, 0, sizeof block);
	block.Width = width;
	block.Height = height;
	block.DepthBase = base;
	block.DepthSkip = 2;
	block.AlphaSkip = 1;
	block.DestSkip = 4;
	block.SourceSkip = sourceSkip;
	block.Depth = Depth;
	block.Alpha = Alpha;
	block.Dest = reinterpret_cast<unsigned char *>(Dest);
	block.Pixels = Pixels;
	block.DepthSource = DepthSource;
	block.Mask = Mask;
	block.Palette = Palette;
	block.RightSkips = RightSkips;
	block.LeftSkips = LeftSkips;
	block.Shades = Shades;
	return block;
}

bool Words(unsigned short const * got, std::vector<unsigned short> const & want)
{
	return std::memcmp(got, want.data(), want.size() * sizeof(unsigned short)) == 0;
}

// The pointers as offsets from their buffers: depth, alpha and destination
// in bytes, pixels, depth source and mask in bytes.
bool Moved(TileSpanTag const & block, int depth, int alpha, int dest, int pixels, int source, int mask)
{
	return reinterpret_cast<unsigned char const *>(block.Depth) - reinterpret_cast<unsigned char const *>(Depth) == depth
		&& reinterpret_cast<unsigned char const *>(block.Alpha) - reinterpret_cast<unsigned char const *>(Alpha) == alpha
		&& block.Dest - reinterpret_cast<unsigned char const *>(Dest) == dest && block.Pixels - Pixels == pixels
		&& block.DepthSource - DepthSource == source && block.Mask - Mask == mask;
}

void TestMasked()
{
	TileSpanTag block = Fresh(4, 3, 0xC0);
	unsigned char const holes[12] = {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1};
	std::memcpy(Mask, holes, sizeof holes);
	TileSpans::Draw_Masked(&block);
	Check("masked: the pixels drawn", Words(Dest, {0xA4B5, 0xEEEE, 0xA6B4, 0xA4B7, 0xEEEE, 0xEEEE, 0xEEEE, 0xA4B6,
		0xA7B1, 0xEEEE, 0xEEEE, 0xEEEE, 0xA7B0, 0xA6B3, 0xA4B2, 0xA7BD, 0xEEEE, 0xEEEE}));
	Check("masked: the depths written", Words(Depth, {0x00C0, 0x0107, 0x00C3, 0x00C6, 0x011C, 0x0123, 0x012A, 0x00C9,
		0x00CC, 0x013F, 0x0146, 0x014D, 0x00CF, 0x00D2, 0x00D5, 0x00D8, 0x0170, 0x0177}));
	Check("masked: the pointers moved", Moved(block, 0x24, 0x1E, 0x24, 9, 9, 12) && block.MaskRow == Mask + 12
		&& block.Clipped == 0);

	// The depth test failing: z from 0x110.
	block = Fresh(3, 2, 0x110);
	std::memset(Mask, 1, 6);
	TileSpans::Draw_Masked(&block);
	Check("masked, depth: only the second row's three", Words(Dest, {0xEEEE, 0xEEEE, 0xEEEE, 0xEEEE, 0xEEEE, 0xA7B6,
		0xA6B1, 0xA4B0, 0xEEEE}) && Words(Depth, {0x0100, 0x0107, 0x010E, 0x0115, 0x011C, 0x0119, 0x011C, 0x011F,
		0x0138}));
	Check("masked, depth: the sources moved for every mask byte", Moved(block, 0x14, 0x10, 0x14, 6, 6, 6));

	// Both clips: the skips at (row + 1) * 48 + 2 + 4, 54 and 102 (left 3
	// and 1, right 0 and 0).
	block = Fresh(4, 2, 0xC0);
	block.LeftClip = 1;
	block.RightClip = 1;
	block.SkipColumn = 2;
	block.SkipRow = 1;
	unsigned char const clipped[8] = {1, 1, 0, 1, 1, 0, 1, 1};
	std::memcpy(Mask, clipped, sizeof clipped);
	TileSpans::Draw_Masked(&block);
	Check("masked, clipped: the pixels drawn", Words(Dest, {0xA4B5, 0xA7B4, 0xEEEE, 0xA4B7, 0xEEEE, 0xEEEE, 0xA6B3,
		0xEEEE, 0xA7B2, 0xA6BD, 0xEEEE}));
	Check("masked, clipped: the depths", Words(Depth, {0x00C0, 0x00C3, 0x010E, 0x00C6, 0x011C, 0x0123, 0x00D2,
		0x0131, 0x00D5, 0x00D8, 0x0146}));
	Check("masked, clipped: the skips taken", Moved(block, 0x18, 0x14, 0x18, 10, 10, 8) && block.Clipped == 1);
}

void TestKeyed()
{
	TileSpanTag block = Fresh(4, 3, 0xC0, 1);
	TileSpans::Draw_Keyed(&block);
	Check("keyed: the pixels drawn", Words(Dest, {0xA4B5, 0xA7B4, 0xA6B7, 0xA4B6, 0xEEEE, 0xEEEE, 0xA6B0, 0xA4B3,
		0xA7B2, 0xA6BD, 0xEEEE, 0xEEEE, 0xA7BF, 0xA6BE, 0xA4B9, 0xA7B8, 0xEEEE, 0xEEEE}));
	Check("keyed: the depths", Words(Depth, {0x00C0, 0x00C3, 0x00C6, 0x00C9, 0x011C, 0x0123, 0x00CF, 0x00D2, 0x00D5,
		0x00D8, 0x0146, 0x014D, 0x00DE, 0x00E1, 0x00E4, 0x00E7, 0x0170, 0x0177}));
	Check("keyed: the pointers moved, the pixels left", Moved(block, 0x24, 0x1E, 0x24, 0, 15, 0));

	block = Fresh(3, 2, 0x110);
	TileSpans::Draw_Keyed(&block);
	Check("keyed, depth: only the second row's three", Words(Dest, {0xEEEE, 0xEEEE, 0xEEEE, 0xEEEE, 0xEEEE, 0xA7B6,
		0xA6B1, 0xA4B0, 0xEEEE}) && Moved(block, 0x14, 0x10, 0x14, 0, 6, 0));

	block = Fresh(3, 2, 0xC0);
	Pixels[1] = 0;
	Pixels[3] = 0;
	TileSpans::Draw_Keyed(&block);
	Check("keyed: a pixel of 0 drawn as nothing", Words(Dest, {0xA4B5, 0xEEEE, 0xA6B7, 0xEEEE, 0xEEEE, 0xEEEE, 0xA6B1,
		0xA4B0, 0xEEEE}) && Words(Depth, {0x00C0, 0x0107, 0x00C6, 0x0115, 0x011C, 0x0123, 0x00CC, 0x00CF, 0x0138}));
}

} // namespace

int main()
{
	TestMasked();
	TestKeyed();
	if (failures == 0) {
		std::printf("w25w_tilespans: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
