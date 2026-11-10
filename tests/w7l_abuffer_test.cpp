// VERIFIES 0x410CE0 (ABuffer::ABuffer)
// VERIFIES 0x410DC0 (ABuffer::BlitTo)
//
// Expected values worked out by hand. The ring of a 6 by 5 view has 30
// words, numbered 1 to 30 here; with the ring's start at word 29 a copy of
// 4 by 2 words reads 29, 30, 1, 2 and 3, 4, 5, 6 (the ring is read as one
// run of words). The target is 8 pixels wide, so each of its rows has 4
// words left after the 4 written.
#include "graphics/abuffer.h"

#include "graphics/surface.h"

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

} // namespace

int main()
{
	ABuffer buffer(RectangleStruct{3, 4, 6, 5});
	BSurface * const surface = static_cast<BSurface *>(buffer.Surface);

	// The constructor.
	Check("constructor: the bounds are kept", buffer.Bounds.X == 3 && buffer.Bounds.Y == 4 && buffer.Bounds.Width == 6 && buffer.Bounds.Height == 5);
	Check("constructor: width and height", buffer.Width == 6 && buffer.Height == 5);
	Check("constructor: two bytes per pixel", buffer.BufferSize == 60);
	Check("constructor: a surface of the view's size", surface != nullptr && surface->GetWidth() == 6 && surface->GetHeight() == 5 && surface->GetPitch() == 12);
	Check("constructor: the ring starts at the surface's first word", surface != nullptr && buffer.BufferHead != nullptr && buffer.BufferHead == surface->Buffer.Block);
	Check("constructor: and ends behind its last", buffer.BufferTail == static_cast<char *>(buffer.BufferHead) + 60);
	Check("constructor: position 0, a full MaxValue", buffer.BufferPosition == 0 && buffer.MaxValue == 0x8000);
	Check("constructor: the surface is unlocked again", surface != nullptr && surface->LockLevel == 0);

	// BlitTo
	unsigned short * const ring = static_cast<unsigned short *>(buffer.BufferHead);
	for (int i = 0; i < 30; ++i) {
		ring[i] = static_cast<unsigned short>(i + 1);
	}
	buffer.BufferPosition = 28 * 2;

	BSurface target(8, 4);
	unsigned short * const pixels = static_cast<unsigned short *>(target.Buffer.Block);
	for (int i = 0; i < 32; ++i) {
		pixels[i] = 0xEEEE;
	}
	buffer.BlitTo(&target, 2, 1, 4, 2);
	{
		unsigned short expected[32];
		for (unsigned short & word : expected) {
			word = 0xEEEE;
		}
		expected[10] = 29;
		expected[11] = 30;
		expected[12] = 1;
		expected[13] = 2;
		expected[18] = 3;
		expected[19] = 4;
		expected[20] = 5;
		expected[21] = 6;
		Check("BlitTo: the ring's words in order, wrapped, one target row down per row", std::memcmp(pixels, expected, sizeof(expected)) == 0);
	}
	Check("BlitTo: the target is unlocked again", target.LockLevel == 0);
	Check("BlitTo: the ring is only read", buffer.BufferPosition == 56 && ring[28] == 29 && ring[0] == 1);

	// Nothing to copy: no rows, or no columns.
	for (int i = 0; i < 32; ++i) {
		pixels[i] = 0xEEEE;
	}
	buffer.BlitTo(&target, 0, 0, 4, 0);
	buffer.BlitTo(&target, 0, 0, 0, 3);
	buffer.BlitTo(&target, 0, 0, 4, -2);
	{
		bool untouched = true;
		for (int i = 0; i < 32; ++i) {
			untouched = untouched && pixels[i] == 0xEEEE;
		}
		Check("BlitTo: no rows or no columns write nothing", untouched && target.LockLevel == 0);
	}

	// The whole view from the ring's start: 6 words per row into a target
	// 8 wide.
	buffer.BufferPosition = 0;
	buffer.BlitTo(&target, 1, 0, 6, 4);
	{
		bool right = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 8; ++column) {
				unsigned short const expected = column >= 1 && column <= 6 ? static_cast<unsigned short>(row * 6 + column) : 0xEEEE;
				right = right && pixels[row * 8 + column] == expected;
			}
		}
		Check("BlitTo: the view's rows from the ring's start", right);
	}

	// A target that cannot be locked gets nothing, and is unlocked all the
	// same.
	{
		void * const block = target.Buffer.Block;
		target.Buffer.Block = nullptr;
		buffer.BlitTo(&target, 0, 0, 4, 2);
		target.Buffer.Block = block;
		Check("BlitTo: a target without memory", target.LockLevel == 0 && pixels[1] == 1);
	}

	buffer.ReleaseSurface();
	Check("ReleaseSurface after the constructor", buffer.Surface == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
