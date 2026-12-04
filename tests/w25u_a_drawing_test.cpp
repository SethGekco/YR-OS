// The drawing code between the functions (wave 25b): the region code of
// a point 0x7BC580, ClipAndLock against the whole surfaces 0x7BBFF0 and
// the plain and transparent copies 0x7BC1F0 and 0x7BC250 (Drawing::BitBlit
// through a BlitPlain or BlitTrans of the destination's pixel size).
// Expected values by hand from the disassembly. No depth or alpha buffer.
// VERIFIES 0x7BC580
// VERIFIES 0x7BBFF0
// VERIFIES 0x7BC1F0
// VERIFIES 0x7BC250
#include "drawing/clip.h"
#include "graphics/cliplock.h"
#include "graphics/surface.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestClipCode()
{
	// Left 10, top 20, right edge 40, bottom edge 60 (both exclusive).
	RectangleStruct const bounds{10, 20, 30, 40};
	Check("code: inside", Clip_Code(&bounds, 15.0, 25.0) == 0);
	Check("code: the corner itself is inside", Clip_Code(&bounds, 10.0, 20.0) == 0);
	Check("code: left", Clip_Code(&bounds, 9.5, 25.0) == 1);
	Check("code: the right edge is out", Clip_Code(&bounds, 40.0, 25.0) == 2);
	Check("code: just before the right edge", Clip_Code(&bounds, 39.9, 59.9) == 0);
	Check("code: the bottom edge is out", Clip_Code(&bounds, 15.0, 60.0) == 4);
	Check("code: above", Clip_Code(&bounds, 15.0, 19.5) == 8);
	Check("code: left and above", Clip_Code(&bounds, 5.0, 19.0) == 9);
	Check("code: right and below", Clip_Code(&bounds, 45.0, 70.0) == 6);
	Check("code: left and below", Clip_Code(&bounds, 5.0, 70.0) == 5);
	Check("code: right and above", Clip_Code(&bounds, 45.0, 0.0) == 10);
	double const nan = std::numeric_limits<double>::quiet_NaN();
	Check("code: a NaN x counts as right", Clip_Code(&bounds, nan, 25.0) == 2);
	Check("code: a NaN y counts as below", Clip_Code(&bounds, 15.0, nan) == 4);
}

// A surface whose locks are recorded.
class LockSurface : public Surface
{
public:
	LockSurface() : Surface(64, 64) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockX = x;
		LockY = y;
		return static_cast<void *>(Pixels + y * 64 + x);
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	unsigned short Pixels[64 * 64];
	int Locks = 0;
	int Unlocks = 0;
	int LockX = -1;
	int LockY = -1;
};

void TestClipAndLockWhole()
{
	LockSurface dest;
	LockSurface source;
	RectangleStruct destRect{3, 5, 10, 8};
	RectangleStruct sourceRect{7, 9, 10, 8};
	bool overlap = true;
	void * destPixels = nullptr;
	void * sourcePixels = nullptr;
	// The whole 64 x 64 surfaces are the clips: the corners are the
	// rectangles' own.
	Check("whole: both locked", Drawing::ClipAndLock(&dest, &destRect, &source, &sourceRect, &overlap, &destPixels,
		&sourcePixels));
	Check("whole: at the rectangles' corners", dest.LockX == 3 && dest.LockY == 5 && source.LockX == 7
		&& source.LockY == 9 && destPixels == dest.Pixels + 5 * 64 + 3 && sourcePixels == source.Pixels + 9 * 64 + 7);
	Check("whole: no overlap between two surfaces", !overlap);
	// Past the right edge: cut to the surface (64 - 60 = 4 wide).
	RectangleStruct wide{60, 0, 10, 8};
	RectangleStruct from{0, 0, 10, 8};
	Check("whole: clipped to the surface", Drawing::ClipAndLock(&dest, &wide, &source, &from, &overlap, &destPixels,
		&sourcePixels) && wide.Width == 4 && from.Width == 4);
	RectangleStruct outside{70, 0, 10, 8};
	RectangleStruct again{0, 0, 10, 8};
	Check("whole: outside, false", !Drawing::ClipAndLock(&dest, &outside, &source, &again, &overlap, &destPixels,
		&sourcePixels) && destPixels == nullptr && sourcePixels == nullptr);
}

void TestCopies()
{
	// One byte a pixel: a 6 x 4 destination and a 5 x 3 source.
	{
		BSurface dest(6, 4, 1, nullptr);
		BSurface source(5, 3, 1, nullptr);
		unsigned char * const to = static_cast<unsigned char *>(dest.Buffer.Block);
		unsigned char * const from = static_cast<unsigned char *>(source.Buffer.Block);
		for (int i = 0; i < 15; ++i) {
			from[i] = static_cast<unsigned char>(0x10 + i);
		}
		from[1] = 0; // transparent for BlitTrans
		RectangleStruct const destRect{1, 1, 2, 2};
		RectangleStruct const sourceRect{0, 0, 2, 2};
		std::memset(to, 0xEE, 24);
		Check("plain 8: drawn", Drawing::BitBlitPlain(&dest, &destRect, &source, &sourceRect));
		Check("plain 8: every pixel copied", to[7] == 0x10 && to[8] == 0 && to[13] == 0x15 && to[14] == 0x16);
		Check("plain 8: the rest kept", to[0] == 0xEE && to[6] == 0xEE && to[9] == 0xEE && to[19] == 0xEE);
		std::memset(to, 0xEE, 24);
		Check("trans 8: drawn", Drawing::BitBlitTrans(&dest, &destRect, &source, &sourceRect));
		Check("trans 8: colour 0 left out", to[7] == 0x10 && to[8] == 0xEE && to[13] == 0x15 && to[14] == 0x16);
		RectangleStruct const empty{0, 0, 2, 0};
		Check("plain 8: nothing, false", !Drawing::BitBlitPlain(&dest, &empty, &source, &sourceRect));
		Check("trans 8: nothing, false", !Drawing::BitBlitTrans(&dest, &empty, &source, &sourceRect));
	}
	// Two bytes a pixel: the unsigned short blitters.
	{
		BSurface dest(6, 4, 2, nullptr);
		BSurface source(5, 3, 2, nullptr);
		unsigned short * const to = static_cast<unsigned short *>(dest.Buffer.Block);
		unsigned short * const from = static_cast<unsigned short *>(source.Buffer.Block);
		for (int i = 0; i < 15; ++i) {
			from[i] = static_cast<unsigned short>(0x1234 + i);
		}
		from[5] = 0;
		RectangleStruct const destRect{2, 0, 3, 2};
		RectangleStruct const sourceRect{0, 0, 3, 2};
		for (int i = 0; i < 24; ++i) {
			to[i] = 0xBEEF;
		}
		Check("plain 16: drawn", Drawing::BitBlitPlain(&dest, &destRect, &source, &sourceRect));
		Check("plain 16: whole pixels copied", to[2] == 0x1234 && to[3] == 0x1235 && to[4] == 0x1236 && to[8] == 0
			&& to[9] == 0x123A && to[10] == 0x123B);
		Check("plain 16: the rest kept", to[1] == 0xBEEF && to[5] == 0xBEEF && to[11] == 0xBEEF && to[14] == 0xBEEF);
		for (int i = 0; i < 24; ++i) {
			to[i] = 0xBEEF;
		}
		Check("trans 16: drawn", Drawing::BitBlitTrans(&dest, &destRect, &source, &sourceRect));
		Check("trans 16: colour 0 left out", to[2] == 0x1234 && to[8] == 0xBEEF && to[9] == 0x123A
			&& to[10] == 0x123B);
	}
}

} // namespace

int main()
{
	TestClipCode();
	TestClipAndLockWhole();
	TestCopies();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_drawing: all checks passed\n");
	return 0;
}
