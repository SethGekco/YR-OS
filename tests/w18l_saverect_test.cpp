// A rectangle of a surface kept in a buffer and put back (wave 18, lower
// range): Drawing::SaveRect and Drawing::RestoreRect.
//
// Expected values by hand from the disassembly: two-byte surfaces of the
// test's own, pixel (x, y) of the source numbered y x 4 + x + 1.
// VERIFIES 0x4371D0
// VERIFIES 0x437290
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/buffer.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned short Pixel(BSurface & surface, int x, int y)
{
	unsigned short const value = *static_cast<unsigned short *>(surface.Lock(x, y));
	surface.Unlock();
	return value;
}

void Put(BSurface & surface, int x, int y, unsigned short value)
{
	*static_cast<unsigned short *>(surface.Lock(x, y)) = value;
	surface.Unlock();
}

void TestSaveRestore()
{
	BSurface source(4, 3);
	BSurface dest(4, 3);
	for (int y = 0; y < 3; ++y) {
		for (int x = 0; x < 4; ++x) {
			Put(source, x, y, static_cast<unsigned short>(y * 4 + x + 1));
			Put(dest, x, y, 0);
		}
	}
	Buffer buffer(2 * 2 * 2);
	std::memset(buffer.Block, 0xEE, 8);

	// Save (1, 1)-(2, 2): 6 7 / 10 11, row by row.
	RectangleStruct const from{1, 1, 2, 2};
	Check("save: answered", Drawing::SaveRect(&source, from, buffer));
	unsigned short words[4];
	std::memcpy(words, buffer.Block, sizeof words);
	Check("save: the block", words[0] == 6 && words[1] == 7 && words[2] == 10 && words[3] == 11);
	Check("save: the source unlocked", source.LockLevel == 0);

	// Restore at (2, 0) of another surface.
	RectangleStruct const to{2, 0, 2, 2};
	Check("restore: answered", Drawing::RestoreRect(&dest, to, buffer));
	Check("restore: the pixels", Pixel(dest, 2, 0) == 6 && Pixel(dest, 3, 0) == 7 && Pixel(dest, 2, 1) == 10
		&& Pixel(dest, 3, 1) == 11);
	Check("restore: the rest kept", Pixel(dest, 0, 0) == 0 && Pixel(dest, 1, 1) == 0 && Pixel(dest, 2, 2) == 0);

	// No width or no height: false, nothing done.
	std::memset(buffer.Block, 0xEE, 8);
	RectangleStruct const flat{1, 1, 2, 0};
	RectangleStruct const thin{1, 1, 0, 2};
	RectangleStruct const negative{1, 1, -2, 2};
	Check("empty: save", !Drawing::SaveRect(&source, flat, buffer) && !Drawing::SaveRect(&source, thin, buffer)
		&& !Drawing::SaveRect(&source, negative, buffer));
	Check("empty: the block untouched", static_cast<unsigned char *>(buffer.Block)[0] == 0xEE);
	Check("empty: restore", !Drawing::RestoreRect(&dest, flat, buffer) && !Drawing::RestoreRect(&dest, thin, buffer));

	// A buffer without a block: the surface's own block, freed after.
	Buffer none(0);
	Check("no block: copied all the same", Drawing::SaveRect(&source, from, none) && none.Block == nullptr);
}

} // namespace

int main()
{
	TestSaveRestore();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_saverect: all passed\n");
	return 0;
}
